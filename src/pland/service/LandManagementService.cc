#include "LandManagementService.h"
#include "LandPriceService.h"

#include "ll/api/coro/CoroTask.h"
#include "pland/economy/EconomySystem.h"
#include "pland/events/domain/LandResizedEvent.h"
#include "pland/events/domain/MemberChangedEvent.h"
#include "pland/events/domain/OwnerChangedEvent.h"
#include "pland/events/economy/LandRefundFailedEvent.h"
#include "pland/events/player/PlayerApplyLandRangeChangeEvent.h"
#include "pland/events/player/PlayerBuyLandEvent.h"
#include "pland/events/player/PlayerChangeLandMemberEvent.h"
#include "pland/events/player/PlayerChangeLandNameEvent.h"
#include "pland/events/player/PlayerDeleteLandEvent.h"
#include "pland/events/player/PlayerRequestChangeLandRangeEvent.h"
#include "pland/events/player/PlayerRequestCreateLandEvent.h"
#include "pland/events/player/PlayerTransferLandEvent.h"
#include "pland/land/Config.h"
#include "pland/land/Land.h"
#include "pland/land/LandHierarchy.h"
#include "pland/land/LandRefundSettlement.h"
#include "pland/land/LandResizeSettlement.h"
#include "pland/land/policy/LandPolicy.h"
#include "pland/land/repo/LandRegistry.h"
#include "pland/land/validator/LandCreateValidator.h"
#include "pland/selector/SelectorId.h"
#include "pland/selector/SelectorManager.h"
#include "pland/selector/land/LandResizeSelector.h"
#include "pland/selector/land/OrdinaryLandCreateSelector.h"
#include "pland/selector/land/SubLandCreateSelector.h"

#include "ll/api/Expected.h"
#include "ll/api/event/ListenerBase.h"
#include "ll/api/event/player/PlayerJoinEvent.h"
#include "ll/api/i18n/I18n.h"
#include <ll/api/event/EventBus.h>


#include <chrono>
#include <mc/world/actor/player/Player.h>
#include <memory>


namespace land {
namespace service {

struct LandManagementService::Impl {
    LandRegistry&     mRegistry;
    SelectorManager&  mSelectorManager;
    LandPriceService& mPriceService;

    [[deprecated]] ll::event::ListenerPtr mLegacyOwnerMigrationListener;

    ll::Expected<> processLandRefund(
        std::shared_ptr<Land> const& land,
        LandRefundSettlement const&  settlement,
        std::string const&           localeCode
    ) {
        if (settlement.amount <= 0) {
            return {};
        }
        auto& economy = EconomySystem::getInstance();
        if (!economy->add(settlement.recipient, settlement.amount)) {
            ll::event::EventBus::getInstance().publish(
                event::LandRefundFailedEvent{land, settlement.recipient, settlement.amount}
            );
            return ll::makeStringError("经济系统异常, 处理退款失败"_trl(localeCode));
        }
        return {};
    }
};

LandManagementService::LandManagementService(
    LandRegistry&     registry,
    SelectorManager&  selectorManager,
    LandPriceService& priceService
)
: impl(std::make_unique<Impl>(registry, selectorManager, priceService)) {
    // TODO: 移除此监听器
    // 虽然 v0.18.0 移除了对 iLand 数据转换的支持，但依然可能有残存的数据未转换
    // 因此这里仅作临时转换处理，待基本无旧数据后，移除此监听器
    impl->mLegacyOwnerMigrationListener =
        ll::event::EventBus::getInstance().emplaceListener<ll::event::PlayerJoinEvent>(
            [this](ll::event::PlayerJoinEvent const& ev) {
                auto& player = ev.self();
                if (player.isSimulatedPlayer()) return;

                auto xuid = player.getXuid();
                auto uuid = player.getUuid();

                // 先收集后迁移: migrateOwner 会触发 observer 取 unique_lock, 不能在 forEachLand 的共享锁内执行
                std::vector<std::shared_ptr<Land>> lands;
                impl->mRegistry.forEachLand([&](std::shared_ptr<Land> const& land) {
                    if (land->isOwnerDataIsXUID() && land->getRawOwner() == xuid) {
                        lands.push_back(land);
                    }
                    return true;
                });
                for (auto& land : lands) {
                    land->migrateOwner(uuid);
                }
            }
        );
}
LandManagementService::~LandManagementService() {
    ll::event::EventBus::getInstance().removeListener(impl->mLegacyOwnerMigrationListener);
}

bool LandManagementService::canManageLand(mce::UUID const& actor, std::shared_ptr<Land> const& land) const {
    return LandPolicy::validateManage(impl->mRegistry, actor, land).has_value();
}

ll::Expected<> LandManagementService::ensureCanManageLand(Player& actor, std::shared_ptr<Land> const& land) const {
    return LandPolicy::validateManage(impl->mRegistry, actor.getUuid(), land);
}

ll::Expected<> LandManagementService::ensureIsOperator(Player& actor) const {
    if (impl->mRegistry.isOperator(actor.getUuid())) {
        return {};
    }
    return ll::makeStringError("仅领地管理员可以执行此操作"_trl(actor.getLocaleCode()));
}

ll::Expected<> LandManagementService::setLandOwnerless(Player& player, std::shared_ptr<Land> const& land) {
    auto settlement = LandPolicy::validateSetOwnerless(impl->mRegistry, impl->mPriceService, player, land);
    if (!settlement) {
        return ll::forwardError(settlement.error());
    }

    auto event = event::PlayerTransferLandBeforeEvent{player, land, mce::UUID::EMPTY()};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    if (auto expected = impl->processLandRefund(land, *settlement, player.getLocaleCode()); !expected) {
        return expected;
    }

    if (!ConfigProvider::getOwnerlessConfig().keepMembersWhenSetOwnerless) {
        land->clearMembers();
    }
    land->setOwner(mce::UUID::EMPTY());
    land->setLastOriginalPurchasePrice(0); // 退款已结清，避免再次退款

    ll::event::EventBus::getInstance().publish(event::PlayerTransferLandAfterEvent{player, land, mce::UUID::EMPTY()});
    return {};
}

ll::Expected<> LandManagementService::requestCreateOrdinaryLand(Player& player, bool is3D) const {
    if (auto expected = LandPolicy::validateCreateOrdinary(impl->mRegistry, player, is3D); !expected) {
        return expected;
    }

    ll::event::EventBus::getInstance().publish(event::PlayerRequestCreateLandEvent{player, LandType::Ordinary});

    auto selector = std::make_shared<OrdinaryLandCreateSelector>(player, is3D);
    if (impl->mSelectorManager.isSelecting(player)) {
        return ll::makeStringError("选区开启失败，当前存在未完成的选区任务"_trl(player.getLocaleCode()));
    }
    if (!impl->mSelectorManager.startSelection(player, std::move(selector))) {
        return ll::makeStringError("选区开启失败，未知错误"_trl(player.getLocaleCode()));
    }
    return {};
}

ll::Expected<> LandManagementService::requestCreateSubLand(Player& player) {
    auto land = impl->mRegistry.getLandAt(player.getPosition(), player.getDimensionId());
    if (!land) {
        return ll::makeStringError("操作失败, 当前位置没有领地"_trl(player.getLocaleCode()));
    }
    return requestCreateSubLand(player, land);
}
ll::Expected<> LandManagementService::requestCreateSubLand(Player& player, std::shared_ptr<Land> const& land) const {
    if (auto expected = LandPolicy::validateCreateSub(impl->mRegistry, player, land); !expected) {
        return expected;
    }

    ll::event::EventBus::getInstance().publish(event::PlayerRequestCreateLandEvent{player, LandType::Sub});

    auto selector = std::make_shared<SubLandCreateSelector>(player, land);
    if (impl->mSelectorManager.isSelecting(player)) {
        return ll::makeStringError("选区开启失败，当前存在未完成的选区任务"_trl(player.getLocaleCode()));
    }
    if (!impl->mSelectorManager.startSelection(player, std::move(selector))) {
        return ll::makeStringError("选区开启失败，未知错误"_trl(player.getLocaleCode()));
    }
    return {};
}

ll::Expected<std::shared_ptr<Land>>
LandManagementService::buyLand(Player& player, std::shared_ptr<OrdinaryLandCreateSelector> selector, int64_t money) {
    assert(selector);
    auto event = event::PlayerBuyLandBeforeEvent{player, money, LandType::Ordinary};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    auto exp = _payMoneyAndCreateOrdinaryLand(player, selector, money);
    if (!exp) {
        return exp;
    }
    selector->invalidate();
    ll::event::EventBus::getInstance().publish(event::PlayerBuyLandAfterEvent{player, exp.value(), money});
    return exp.value();
}

ll::Expected<std::shared_ptr<Land>>
LandManagementService::buyLand(Player& player, std::shared_ptr<SubLandCreateSelector> selector, int64_t money) {
    assert(selector != nullptr);
    auto event = event::PlayerBuyLandBeforeEvent{player, money, LandType::Sub};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }
    auto exp = _payMoneyAndCreateSubLand(player, selector, money);
    if (!exp) {
        return exp;
    }
    selector->invalidate();
    ll::event::EventBus::getInstance().publish(event::PlayerBuyLandAfterEvent{player, exp.value(), money});
    return exp.value();
}

ll::Expected<> LandManagementService::handleChangeRange(
    Player&                             player,
    std::shared_ptr<LandResizeSelector> selector,
    LandResizeSettlement const&         settlement
) {
    auto land = selector->tryGetLand();
    if (!land) {
        return ll::makeStringError("获取领地失败"_trl(player.getLocaleCode()));
    }

    auto range = selector->newLandAABB();
    assert(range.has_value());
    if (auto expected = LandPolicy::validateResize(impl->mRegistry, player, land, *range); !expected) {
        return expected;
    }

    auto event = event::PlayerApplyLandRangeChangeBeforeEvent{player, land, *range, settlement};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    auto expected = _processResizeSettlement(player, settlement);
    if (!expected) return expected;

    expected = _applyRangeChange(player, land, *range);
    if (!expected) return expected;

    land->setLastOriginalPurchasePrice(settlement.newTotalPrice);
    selector->invalidate();

    ll::event::EventBus::getInstance().publish(
        event::PlayerApplyLandRangeChangeAfterEvent{player, land, *range, settlement}
    );
    return {};
}


ll::Expected<> LandManagementService::ensurePlayerLandCountLimit(mce::UUID const& uuid) const {
    return LandPolicy::validatePlayerLandCount(impl->mRegistry, uuid);
}
ll::Expected<>
LandManagementService::setLandTeleportPos(Player& player, std::shared_ptr<Land> const& land, Vec3 point) {
    if (auto expected = LandPolicy::validateSetTeleportPos(impl->mRegistry, player, land, point); !expected) {
        return expected;
    }
    if (!land->setTeleportPos(LandPos::make(point))) {
        return ll::makeStringError("设置传送点失败"_trl(player.getLocaleCode()));
    }
    return {};
}
ll::Expected<> LandManagementService::deleteLand(Player& player, std::shared_ptr<Land> ptr, DeletePolicy policy) {
    auto settlement = LandPolicy::validateDelete(impl->mRegistry, impl->mPriceService, player, ptr, policy);
    if (!settlement) {
        return ll::forwardError(settlement.error());
    }

    auto event = event::PlayerDeleteLandBeforeEvent{player, ptr};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    auto expected = _processDeleteLand(player, ptr, policy);
    if (!expected) return expected;

    if (auto refund = impl->processLandRefund(ptr, *settlement, player.getLocaleCode()); !refund) {
        return refund;
    }
    return {};
}
ll::Expected<> LandManagementService::setLandName(Player& player, std::shared_ptr<Land> const& land, std::string name) {
    if (auto expected = LandPolicy::validateSetName(impl->mRegistry, player, land, name); !expected) {
        return expected;
    }

    auto event = event::PlayerChangeLandNameBeforeEvent{player, land, name};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    land->setName(name);

    ll::event::EventBus::getInstance().publish(event::PlayerChangeLandNameAfterEvent{player, land, name});
    return {};
}

ll::Expected<> LandManagementService::setLandPermTable(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    LandPermTable const&         permTable
) {
    if (auto expected = LandPolicy::validateSetPermTable(impl->mRegistry, player, land); !expected) {
        return expected;
    }

    land->setPermTable(permTable);
    return {};
}

ll::Expected<> LandManagementService::transferLand(Player& player, std::shared_ptr<Land> const& land, Player& target) {
    return transferLand(player, land, target.getUuid());
}

ll::Expected<>
LandManagementService::transferLand(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target) {
    if (auto expected = LandPolicy::validateTransfer(impl->mRegistry, player, land, target); !expected) {
        return expected;
    }

    auto event = event::PlayerTransferLandBeforeEvent{player, land, target};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    land->setOwner(target);

    ll::event::EventBus::getInstance().publish(event::PlayerTransferLandAfterEvent{player, land, target});
    return {};
}

ll::Expected<> LandManagementService::requestChangeRange(Player& player, std::shared_ptr<Land> const& land) {
    if (auto expected = LandPolicy::validateResize(impl->mRegistry, player, land); !expected) {
        return expected;
    }

    auto event = event::PlayerRequestChangeLandRangeBeforeEvent{player, land};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    auto selector = std::make_shared<LandResizeSelector>(player, land);
    if (impl->mSelectorManager.isSelecting(player)) {
        return ll::makeStringError("选区开启失败，当前存在未完成的选区任务"_trl(player.getLocaleCode()));
    }
    if (!impl->mSelectorManager.startSelection(player, std::move(selector))) {
        return ll::makeStringError("选区开启失败，未知错误"_trl(player.getLocaleCode()));
    }

    ll::event::EventBus::getInstance().publish(event::PlayerRequestChangeLandRangeAfterEvent{player, land});
    return {};
}

ll::Expected<>
LandManagementService::addMember(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target) {
    if (auto expected = LandPolicy::validateAddMember(impl->mRegistry, player, land, target); !expected) {
        return expected;
    }

    auto event = event::PlayerChangeLandMemberBeforeEvent{player, land, target, true};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    if (!land->addLandMember(target)) {
        return ll::makeStringError("操作失败，添加领地成员失败"_trl(player.getLocaleCode()));
    }
    ll::event::EventBus::getInstance().publish(event::PlayerChangeLandMemberAfterEvent{player, land, target, true});
    return {};
}

ll::Expected<>
LandManagementService::removeMember(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target) {
    if (auto expected = LandPolicy::validateRemoveMember(impl->mRegistry, player, land, target); !expected) {
        return expected;
    }

    auto event = event::PlayerChangeLandMemberBeforeEvent{player, land, target, false};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    if (!land->removeLandMember(target)) {
        return ll::makeStringError("操作失败，移除领地成员失败"_trl(player.getLocaleCode()));
    }
    ll::event::EventBus::getInstance().publish(event::PlayerChangeLandMemberAfterEvent{player, land, target, false});
    return {};
}

ll::Expected<>
LandManagementService::_applyRangeChange(Player& player, std::shared_ptr<Land> const& land, LandAABB const& newRange) {
    if (!land->_setAABB(newRange)) {
        return ll::makeStringError("操作失败，当前领地无法调整大小"_trl(player.getLocaleCode()));
    }
    impl->mRegistry.refreshLandRange(land);
    ll::event::EventBus::getInstance().publish(event::LandResizedEvent{land, newRange});
    return {};
}

ll::Expected<std::shared_ptr<Land>> LandManagementService::_payMoneyAndCreateOrdinaryLand(
    Player&                                     player,
    std::shared_ptr<OrdinaryLandCreateSelector> selector,
    int64_t                                     money
) {
    assert(selector != nullptr);
    auto& economy = EconomySystem::getInstance();
    if (!economy->reduce(player.getUuid(), money)) {
        return ll::makeStringError("您的余额不足，无法购买"_trl(player.getLocaleCode()));
    }
    auto land = selector->newLand();
    land->setLastOriginalPurchasePrice(money);

    auto exp = _addOrdinaryLand(player, land);
    if (!exp) {
        (void)economy->add(player.getUuid(), money);
        return ll::makeStringError(exp.error().message());
    }
    return land;
}

ll::Expected<> LandManagementService::_addOrdinaryLand(Player& player, std::shared_ptr<Land> ptr) {
    assert(ptr != nullptr);
    if (auto res = LandPolicy::validateCreateOrdinary(impl->mRegistry, ptr); !res) {
        return res;
    }
    return impl->mRegistry.addOrdinaryLand(ptr);
}

ll::Expected<std::shared_ptr<Land>> LandManagementService::_payMoneyAndCreateSubLand(
    Player&                                player,
    std::shared_ptr<SubLandCreateSelector> selector,
    int64_t                                money
) {
    assert(selector != nullptr);
    auto parent = selector->tryGetParentLand();
    if (!parent) {
        return ll::makeStringError("操作失败，领地不存在"_trl(player.getLocaleCode()));
    }
    if (auto manageCheck = LandPolicy::validateManage(impl->mRegistry, player.getUuid(), parent); !manageCheck) {
        return ll::forwardError(manageCheck.error());
    }
    auto& economy = EconomySystem::getInstance();
    if (!economy->reduce(player.getUuid(), money)) {
        return ll::makeStringError("您的余额不足，无法购买"_trl(player.getLocaleCode()));
    }

    auto sub = selector->newSubLand();
    sub->setLastOriginalPurchasePrice(money);

    auto exp = _ensureAndAttachSubLand(player, parent, sub);
    if (!exp) {
        (void)economy->add(player.getUuid(), money);
        return ll::makeStringError(exp.error().message());
    }
    return sub;
}

ll::Expected<> LandManagementService::_ensureAndAttachSubLand(
    Player&               player,
    std::shared_ptr<Land> parent,
    std::shared_ptr<Land> sub
) {
    auto expected = LandPolicy::validateCreateSub(impl->mRegistry, player.getUuid(), parent, sub);
    if (expected) {
        // 验证通过，进行附加操作
        expected = LandHierarchy::attachSubLand(impl->mRegistry, parent, sub);
    }

    if (!expected) {
        return expected;
    }
    return {};
}

ll::Expected<> LandManagementService::_processResizeSettlement(Player& player, LandResizeSettlement const& settlement) {
    auto& economy = EconomySystem::getInstance();
    switch (settlement.type) {
    case LandResizeSettlement::Type::Pay:
        if (!economy->reduce(player.getUuid(), settlement.amount)) {
            return ll::makeStringError("您的余额不足，无法购买"_trl(player.getLocaleCode()));
        }
        break;
    case LandResizeSettlement::Type::Refund:
        if (!economy->add(player.getUuid(), settlement.amount)) {
            return ll::makeStringError("经济系统异常,退还差价失败"_trl(player.getLocaleCode()));
        }
        break;
    default:;
    }
    return {};
}
ll::Expected<>
LandManagementService::_processDeleteLand(Player& player, std::shared_ptr<Land> const& land, DeletePolicy policy) {
    std::unordered_set<std::shared_ptr<Land>> influence;

    ll::Expected<> expected;
    switch (policy) {
    case DeletePolicy::CurrentOnly:
        influence.insert(land);
        expected = land->isOrdinaryLand() ? impl->mRegistry.removeOrdinaryLand(land)
                                          : LandHierarchy::deleteSubLand(impl->mRegistry, land);
        break;
    case DeletePolicy::Recursive:
        influence = LandHierarchy::getSelfAndDescendants(impl->mRegistry, land);
        expected  = LandHierarchy::deleteLandRecursive(impl->mRegistry, land);
        break;
    case DeletePolicy::PromoteChildren:
        influence.insert(land);
        expected = LandHierarchy::deleteParentLandAndPromoteChildren(impl->mRegistry, land);
        break;
    case DeletePolicy::TransferChildren:
        influence.insert(land);
        expected = LandHierarchy::deleteMixLandAndTransferChildren(impl->mRegistry, land);
        break;
    }
    if (expected) {
        for (auto const& ld : influence) {
            ll::event::EventBus::getInstance().publish(event::PlayerDeleteLandAfterEvent(player, ld));
        }
    }
    return expected;
}


} // namespace service
} // namespace land
