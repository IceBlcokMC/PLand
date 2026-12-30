#include "SelectorManager.h"
#include "ISelector.h"
#include "pland/PLand.h"
#include "pland/internal/BiMap.h"
#include "pland/selector/SelectorBase.h"
#include "pland/selector/SelectorId.h"

#include "ll/api/chrono/GameChrono.h"
#include "ll/api/coro/ConditionVariable.h"
#include "ll/api/coro/CoroTask.h"
#include "ll/api/event/EventBus.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/player/PlayerDisconnectEvent.h"
#include "ll/api/event/player/PlayerInteractBlockEvent.h"
#include "ll/api/thread/ServerThreadExecutor.h"

#include "mc/platform/UUID.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/item/Item.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <ranges>

#include <absl/container/flat_hash_map.h>
#include <absl/container/flat_hash_set.h>


namespace land {

class CooldownLock {
    ll::coro::Duration                           mCooldown;
    std::shared_ptr<ll::coro::ConditionVariable> mInterruptableSleep{nullptr};
    std::shared_ptr<std::atomic<bool>>           mAbortFlag{nullptr};
    ll::thread::ServerThreadExecutor const&      mExecutor;
    absl::flat_hash_set<mce::UUID>               mCoolingPlayers;

public:
    explicit CooldownLock(ll::coro::Duration cooldown, ll::thread::ServerThreadExecutor const& exec)
    : mCooldown(cooldown),
      mInterruptableSleep(std::make_shared<ll::coro::ConditionVariable>()),
      mAbortFlag(std::make_shared<std::atomic<bool>>(false)),
      mExecutor(exec) {}

    ~CooldownLock() {
        mAbortFlag->store(true);
        mInterruptableSleep->notifyAll(true); // inplace
    }

    bool tryTrigger(mce::UUID const& uuid) {
        auto [_, inserted] = mCoolingPlayers.insert(uuid);
        if (!inserted) {
            return false;
        }

        ll::coro::keepThis([this, uuid, sleep = mInterruptableSleep, abort = mAbortFlag]() -> ll::coro::CoroTask<> {
            co_await sleep->waitFor(mCooldown);
            if (abort->load()) {
                co_return;
            }
            this->mCoolingPlayers.erase(uuid);
        }).launch(mExecutor);
        return true;
    }
};


struct SelectorManager::Impl {
    absl::flat_hash_map<SelectorId, SharedSelector> selectors_{};
    internal::BiMap<SelectorId, mce::UUID>          mapping_{};

    SelectorId::type nextId{1}; // 0 is reserved for invalid

    std::unique_ptr<CooldownLock> mDebouncer{nullptr};

    ll::event::ListenerPtr                       mListener{nullptr};
    std::shared_ptr<std::atomic<bool>>           mCoroStop{nullptr};
    std::shared_ptr<ll::coro::ConditionVariable> mInterruptableSleep{nullptr};

    ll::event::ListenerPtr mPlayerDisconnectListener;

    SelectorId emplace(Player& player, SharedSelector selector) {
        if (selector->id_ != kInvalidSelectorId) {
            return kInvalidSelectorId; // already has an id
        }
        remove(player.getUuid()); // 清理该玩家尚未被 tick 回收的旧选区
        auto id = nextId++;
        selectors_.emplace(id, selector);
        mapping_.emplace(id, player.getUuid());
        selector->id_.v = id;
        return SelectorId{id};
    }
    bool remove(SelectorId id) {
        if (id == kInvalidSelectorId) {
            return false;
        }
        auto iter = selectors_.find(id);
        if (iter == selectors_.end()) {
            return false;
        }
        iter->second->invalidate();
        selectors_.erase(iter);
        mapping_.erase_by_key(id);
        return true;
    }
    SelectorId getSelectorId(mce::UUID const& uuid) const {
        SelectorId res{};
        mapping_.reverse_get(uuid, [&res](SelectorId id_) { res = id_; });
        return res;
    }
    bool remove(mce::UUID const& uuid) { return remove(getSelectorId(uuid)); }
};

SelectorManager::SelectorManager() : impl(std::make_unique<Impl>()) {
    impl->mDebouncer =
        std::make_unique<CooldownLock>(std::chrono::milliseconds(200), ll::thread::ServerThreadExecutor::getDefault());

    impl->mListener = ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerInteractBlockEvent>(
        [this](ll::event::PlayerInteractBlockEvent const& ev) {
            auto& player = ev.self();

            if (player.isSimulatedPlayer() || !isSelecting(player)) {
                return;
            }

            auto selector = getSelector(player);
            if (!selector || !selector->isValid()) {
                return;
            }

            // fast-path
            if (auto item = ev.item().mItem) {
                assert(item->mFullName->mStr == ev.item().getTypeName());
                if (!selector->matchesToolType(item->mFullName.get())) {
                    return;
                }
            } else {
                if (!selector->matchesToolType(ev.item().getTypeName())) {
                    return;
                }
            }

            if (impl->mDebouncer->tryTrigger(player.getUuid())) {
                selector->selectNext(player, ev.blockPos());
            }
        }
    );

    impl->mPlayerDisconnectListener =
        ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerDisconnectEvent>(
            [this](ll::event::PlayerDisconnectEvent const& ev) { impl->remove(ev.self().getUuid()); }
        );

    impl->mCoroStop           = std::make_shared<std::atomic<bool>>(false);
    impl->mInterruptableSleep = std::make_shared<ll::coro::ConditionVariable>();
    ll::coro::keepThis([sleep = impl->mInterruptableSleep, stop = impl->mCoroStop, this]() -> ll::coro::CoroTask<> {
        while (!stop->load()) {
            co_await sleep->waitFor(ll::chrono::ticks(20));
            if (stop->load()) {
                break;
            }

            auto iter = impl->selectors_.begin();
            while (iter != impl->selectors_.end()) {
                auto& selector = iter->second;

                try {
                    if (!selector->isValid()) {
                        impl->mapping_.erase_by_key(iter->first);
                        impl->selectors_.erase(iter++);
                        continue;
                    }
                    selector->tick();
                    ++iter;
                } catch (std::exception const& e) {
                    try {
                        selector->invalidate(); // try to invalidate the selector
                    } catch (...) {}

                    impl->mapping_.erase_by_key(iter->first);
                    impl->selectors_.erase(iter++);
                    land::PLand::getInstance().getSelf().getLogger().error(
                        "SelectorManager: Exception in selector tick: {}",
                        e.what()
                    );
                } catch (...) {
                    try {
                        selector->invalidate(); // try to invalidate the selector
                    } catch (...) {}

                    impl->mapping_.erase_by_key(iter->first);
                    impl->selectors_.erase(iter++);
                    land::PLand::getInstance().getSelf().getLogger().error(
                        "SelectorManager: Unknown exception in selector tick"
                    );
                }
            }
        }
        co_return;
    }).launch(ll::thread::ServerThreadExecutor::getDefault());
}

SelectorManager::~SelectorManager() {
    ll::event::EventBus::getInstance().removeListener(impl->mListener);
    ll::event::EventBus::getInstance().removeListener(impl->mPlayerDisconnectListener);

    impl->selectors_.clear();
    impl->mCoroStop->store(true);
    impl->mInterruptableSleep->notifyAll(true);
}

SelectorId SelectorManager::startSelectionImpl(Player& player, std::shared_ptr<SelectorBase> selector) {
    return impl->emplace(player, std::move(selector));
}


bool SelectorManager::hasSelector(SelectorId id) const { return impl->selectors_.contains(id); }
bool SelectorManager::isSelecting(mce::UUID const& uuid) const {
    auto selector = getSelector(uuid);
    return selector && selector->isValid();
}
bool SelectorManager::isSelecting(Player& player) const { return isSelecting(player.getUuid()); }


SharedSelector SelectorManager::getSelector(SelectorId id) const {
    auto it = impl->selectors_.find(id);
    if (it != impl->selectors_.end()) {
        return it->second;
    }
    return nullptr;
}
SharedSelector SelectorManager::getSelector(mce::UUID const& uuid) const {
    return getSelector(impl->getSelectorId(uuid));
}
SharedSelector SelectorManager::getSelector(Player& player) const { return getSelector(player.getUuid()); }


void SelectorManager::stopSelection(SelectorId id) { impl->remove(id); }
void SelectorManager::stopSelection(mce::UUID const& uuid) { impl->remove(uuid); }
void SelectorManager::stopSelection(Player& player) { return stopSelection(player.getUuid()); }

void SelectorManager::forEach(ForEachFunc const& func) const {
    for (auto const& selector : impl->selectors_ | std::views::values) {
        bool isContinue = func(selector);
        if (!isContinue) {
            break;
        }
    }
}

} // namespace land