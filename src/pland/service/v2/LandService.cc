#include "LandService.h"
#include "IService.h"

#include "pland/PLand.h"
#include "pland/aabb/LandPos.h"
#include "pland/economy/EconomySystem.h"
#include "pland/enums/LandRemovalPolicy.h"
#include "pland/events/domain/LandResizedEvent.h"
#include "pland/events/economy/LandRefundFailedEvent.h"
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
#include "pland/land/LandResizeSettlement.h"
#include "pland/land/repo/LandRegistry.h"
#include "pland/service/LandPriceService.h"

#include "ll/api/event/EventBus.h"
#include "ll/api/i18n/I18n.h"

#include "mc/world/actor/player/Player.h"

#include <unordered_set>

namespace land::service {

struct LandService::Impl {
    LandRegistry&     mRegistry;
    LandPriceService& mPrice;
    bool              mInitialized{false};

    Impl(PLand& mod, LandPriceService& price) : mRegistry(mod.getLandRegistry()), mPrice(price) {}

    ll::Expected<> applyRefundSettlement(
        std::shared_ptr<Land> const& land,
        LandRefundSettlement const&  refund,
        std::string_view             localeCode
    ) const {
        if (refund.amount <= 0) {
            return {};
        }
        auto& economy = EconomySystem::getInstance();
        if (!economy->add(refund.recipient, refund.amount)) {
            // TODO: LandRefundFailedEvent 以引用保存 UUID，事件对象生命周期不能超过调用方传入的 UUID
            ll::event::EventBus::getInstance().publish(
                event::LandRefundFailedEvent{land, refund.recipient, refund.amount}
            );
            return ll::makeStringError("经济系统异常, 处理退款失败"_trl(localeCode));
        }
        return {};
    }

    ll::Expected<> revertRefundSettlement(LandRefundSettlement const& refund) const {
        if (refund.amount <= 0) {
            return {};
        }
        auto& economy = EconomySystem::getInstance();
        if (!economy->reduce(refund.recipient, refund.amount)) {
            return ll::makeStringError("经济系统异常, 撤销退款失败"_tr());
        }
        return {};
    }

    ll::Expected<> deleteLandByPolicy(Player& player, std::shared_ptr<Land> const& land, LandRemovalPolicy policy) {
        std::unordered_set<std::shared_ptr<Land>> deleted;
        ll::Expected<>                            res;
        switch (policy) {
        case LandRemovalPolicy::CurrentOnly:
            deleted.insert(land);
            res = land->isOrdinaryLand() ? mRegistry.removeOrdinaryLand(land)
                                         : LandHierarchy::deleteSubLand(mRegistry, land);
            break;
        case LandRemovalPolicy::Recursive:
            deleted = LandHierarchy::getSelfAndDescendants(mRegistry, land);
            res     = LandHierarchy::deleteLandRecursive(mRegistry, land);
            break;
        case LandRemovalPolicy::PromoteChildren:
            deleted.insert(land);
            res = LandHierarchy::deleteParentLandAndPromoteChildren(mRegistry, land);
            break;
        case LandRemovalPolicy::TransferChildren:
            deleted.insert(land);
            res = LandHierarchy::deleteMixLandAndTransferChildren(mRegistry, land);
            break;
        }
        if (res) {
            // 只有真正被删除的领地才发布删除后事件，被提升或移交的子领地仍然存在
            for (auto const& ld : deleted) {
                ll::event::EventBus::getInstance().publish(event::PlayerDeleteLandAfterEvent(player, ld));
            }
        }
        return res;
    }

    ll::Expected<LandResizeSettlement>
    calculateResizeSettlement(Player& player, std::shared_ptr<Land> const& land, LandAABB const& newRange) const {
        auto localeCode = player.getLocaleCode();
        auto oldPrice   = land->getLastOriginalPurchasePrice();

        LandResizeSettlement settlement{};
        settlement.newTotalPrice = oldPrice;
        settlement.type          = LandResizeSettlement::Type::NoChange;
        settlement.amount        = 0;

        if (!ConfigProvider::isEconomySystemEnabled()) {
            return settlement;
        }
        auto price = mPrice.getOrdinaryLandPrice(newRange, land->getDimensionId(), land->is3D());
        if (!price) {
            return ll::makeStringError("价格表达式解析失败，请联系管理员"_trl(localeCode));
        }
        settlement.newTotalPrice = price->mDiscountedPrice;
        auto diff                = settlement.newTotalPrice - oldPrice;
        if (diff > 0) {
            settlement.type   = LandResizeSettlement::Type::Pay;
            settlement.amount = diff;
        } else if (diff < 0) {
            settlement.type   = LandResizeSettlement::Type::Refund;
            settlement.amount = -diff;
        }
        return settlement;
    }

    ll::Expected<> applyResizeSettlement(Player& player, LandResizeSettlement const& settlement) const {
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
        default:
            break;
        }
        return {};
    }

    void revertResizeSettlement(Player& player, LandResizeSettlement const& settlement) const {
        auto& economy = EconomySystem::getInstance();
        switch (settlement.type) {
        case LandResizeSettlement::Type::Pay:
            (void)economy->add(player.getUuid(), settlement.amount);
            break;
        case LandResizeSettlement::Type::Refund:
            (void)economy->reduce(player.getUuid(), settlement.amount);
            break;
        default:
            break;
        }
    }

    ll::Expected<LandBuySettlement>
    calculateOrdinaryBuySettlement(std::shared_ptr<Land> const& land, mce::UUID const& payerUuid) const {
        LandBuySettlement settlement{payerUuid, 0};
        if (!ConfigProvider::isEconomySystemEnabled()) {
            return settlement;
        }
        auto price = mPrice.getOrdinaryLandPrice(land->getAABB(), land->getDimensionId(), land->is3D());
        if (!price) {
            return ll::makeStringError("价格表达式解析失败，请联系管理员"_tr());
        }
        settlement.amount = price->mDiscountedPrice;
        return settlement;
    }

    ll::Expected<LandBuySettlement>
    calculateSubBuySettlement(std::shared_ptr<Land> const& sub, mce::UUID const& payerUuid) const {
        LandBuySettlement settlement{payerUuid, 0};
        if (!ConfigProvider::isEconomySystemEnabled()) {
            return settlement;
        }
        auto price = mPrice.getSubLandPrice(sub->getAABB(), sub->getDimensionId());
        if (!price) {
            return ll::makeStringError("价格表达式解析失败，请联系管理员"_tr());
        }
        settlement.amount = price->mDiscountedPrice;
        return settlement;
    }

    ll::Expected<>
    payForLand(Player& player, LandBuySettlement const& settlement, LandType landType, int64_t& actualCost) {
        actualCost       = settlement.amount;
        auto beforeEvent = event::PlayerBuyLandBeforeEvent{player, actualCost, landType};
        ll::event::EventBus::getInstance().publish(beforeEvent);
        if (beforeEvent.isCancelled()) {
            return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
        }
        auto& economy = EconomySystem::getInstance();
        if (!economy->reduce(settlement.payerUuid, actualCost)) {
            return ll::makeStringError("您的余额不足，无法购买"_trl(player.getLocaleCode()));
        }
        return {};
    }

    void revertBuyPayment(mce::UUID const& payerUuid, int64_t actualCost) const {
        if (actualCost <= 0) {
            return;
        }
        (void)EconomySystem::getInstance()->add(payerUuid, actualCost);
    }

    static void
    publishBuyAfter(Player& player, std::shared_ptr<Land> const& land, int64_t actualCost, LandType landType) {
        ll::event::EventBus::getInstance().publish(event::PlayerBuyLandAfterEvent{player, land, actualCost});
        ll::event::EventBus::getInstance().publish(event::PlayerRequestCreateLandEvent{player, landType});
    }
};

LandService::LandService(PLand& mod, LandPriceService& price) : impl(std::make_unique<Impl>(mod, price)) {}

LandService::~LandService() { (void)teardown(); }

ll::Expected<> LandService::init() {
    if (impl->mInitialized) {
        return ll::makeStringError("领地服务已初始化"_tr());
    }
    impl->mInitialized = true;
    return {};
}

ll::Expected<> LandService::teardown() {
    if (!impl->mInitialized) {
        return {};
    }
    impl->mInitialized = false;
    return {};
}

ll::Expected<> LandService::reload() {
    if (!impl->mInitialized) {
        return {};
    }
    teardown();
    return init();
}

bool LandService::canManageLand(mce::UUID const& uuid, std::shared_ptr<Land> const& land) const {
    return LandPolicy::validateManage(impl->mRegistry, uuid, land).has_value();
}

bool LandService::canCreateLand(Player& player, bool is3D) const {
    return LandPolicy::validateCreateOrdinary(impl->mRegistry, player, is3D).has_value();
}

bool LandService::canCreateSubLand(Player& player, std::shared_ptr<Land> const& parent) const {
    return parent && LandPolicy::validateCreateSub(impl->mRegistry, player, parent).has_value();
}

bool LandService::canResizeLand(Player& player, std::shared_ptr<Land> const& land) const {
    return LandPolicy::validateResize(impl->mRegistry, player, land).has_value();
}

bool LandService::canDeleteLand(Player& player, std::shared_ptr<Land> const& land, LandRemovalPolicy policy) const {
    return LandPolicy::validateDelete(impl->mRegistry, impl->mPrice, player, land, policy).has_value();
}

ll::Expected<LandRefundSettlement>
LandService::getRefundSettlement(std::shared_ptr<Land> const& land, bool recursive) const {
    if (!land) {
        return ll::makeStringError("操作失败，领地不存在"_tr());
    }
    return LandPolicy::validateRefund(impl->mPrice, land, recursive);
}

ll::Expected<LandResizeSettlement>
LandService::getResizeSettlement(Player& player, std::shared_ptr<Land> const& land, LandAABB newRange) const {
    if (!land) {
        return ll::makeStringError("操作失败，领地不存在"_tr());
    }
    newRange.canonicalize();
    return impl->calculateResizeSettlement(player, land, newRange);
}

ll::Expected<> LandService::registerOrdinaryLand(std::shared_ptr<Land> const& land) {
    if (auto res = LandPolicy::validateCreateOrdinary(impl->mRegistry, land); !res) {
        return res;
    }
    // TODO: 后续补领地注册/创建事件
    return impl->mRegistry.addOrdinaryLand(land);
}

ll::Expected<> LandService::registerSubLand(std::shared_ptr<Land> const& parent, std::shared_ptr<Land> const& sub) {
    if (!sub) {
        return ll::makeStringError("操作失败，领地不存在"_tr());
    }
    if (auto res = LandPolicy::validateCreateSub(impl->mRegistry, sub->getOwner(), parent, sub); !res) {
        return res;
    }
    return LandHierarchy::attachSubLand(impl->mRegistry, parent, sub);
}

ll::Expected<LandBuySettlement>
LandService::getOrdinaryLandSettlement(std::shared_ptr<Land> const& land, mce::UUID const& payerUuid) const {
    if (!land) {
        return ll::makeStringError("操作失败，领地不存在"_tr());
    }
    return impl->calculateOrdinaryBuySettlement(land, payerUuid);
}

ll::Expected<LandBuySettlement>
LandService::getSubLandSettlement(std::shared_ptr<Land> const& sub, mce::UUID const& payerUuid) const {
    if (!sub) {
        return ll::makeStringError("操作失败，领地不存在"_tr());
    }
    return impl->calculateSubBuySettlement(sub, payerUuid);
}

ll::Expected<>
LandService::buyOrdinaryLand(Player& player, std::shared_ptr<Land> const& land, LandBuySettlement const& settlement) {
    if (auto res = LandPolicy::validateCreateOrdinary(impl->mRegistry, land); !res) {
        return res;
    }

    int64_t actualCost = 0;
    if (auto res = impl->payForLand(player, settlement, LandType::Ordinary, actualCost); !res) {
        return res;
    }

    land->setLastOriginalPurchasePrice(actualCost);
    if (auto res = impl->mRegistry.addOrdinaryLand(land); !res) {
        impl->revertBuyPayment(settlement.payerUuid, actualCost);
        return res;
    }

    Impl::publishBuyAfter(player, land, actualCost, LandType::Ordinary);
    return {};
}

ll::Expected<> LandService::buySubLand(
    Player&                      player,
    std::shared_ptr<Land> const& parent,
    std::shared_ptr<Land> const& sub,
    LandBuySettlement const&     settlement
) {
    if (auto res = LandPolicy::validateCreateSub(impl->mRegistry, player.getUuid(), parent, sub); !res) {
        return res;
    }

    int64_t actualCost = 0;
    if (auto res = impl->payForLand(player, settlement, LandType::Sub, actualCost); !res) {
        return res;
    }

    sub->setLastOriginalPurchasePrice(actualCost);
    if (auto res = LandHierarchy::attachSubLand(impl->mRegistry, parent, sub); !res) {
        impl->revertBuyPayment(settlement.payerUuid, actualCost);
        return res;
    }

    Impl::publishBuyAfter(player, sub, actualCost, LandType::Sub);
    return {};
}

ll::Expected<std::shared_ptr<Land>> LandService::buyOrdinaryLand(Player& player, LandAABB range, bool is3D) {
    range.canonicalize();
    auto land       = Land::make(range, player.getDimensionId(), is3D, player.getUuid());
    auto settlement = getOrdinaryLandSettlement(land, player.getUuid());
    if (!settlement) {
        return ll::forwardError(settlement.error());
    }
    if (auto res = buyOrdinaryLand(player, land, *settlement); !res) {
        return ll::forwardError(res.error());
    }
    return land;
}

ll::Expected<std::shared_ptr<Land>>
LandService::buySubLand(Player& player, std::shared_ptr<Land> const& parent, LandAABB range) {
    if (!parent) {
        return ll::makeStringError("操作失败，领地不存在"_tr());
    }
    range.canonicalize();
    auto sub        = Land::make(range, parent->getDimensionId(), true, parent->getOwner());
    auto settlement = getSubLandSettlement(sub, player.getUuid());
    if (!settlement) {
        return ll::forwardError(settlement.error());
    }
    if (auto res = buySubLand(player, parent, sub, *settlement); !res) {
        return ll::forwardError(res.error());
    }
    return sub;
}

ll::Expected<> LandService::resizeLand(Player& player, std::shared_ptr<Land> const& land, LandAABB newRange) {
    auto localeCode = player.getLocaleCode();
    newRange.canonicalize();
    if (auto res = LandPolicy::validateResize(impl->mRegistry, player, land, newRange); !res) {
        return res;
    }

    auto settlement = impl->calculateResizeSettlement(player, land, newRange);
    if (!settlement) {
        return ll::forwardError(settlement.error());
    }

    // TODO: 事件编排待统一，暂未发布 PlayerApplyLandRangeChangeBeforeEvent 与 PlayerApplyLandRangeChangeAfterEvent
    auto requestEvent = event::PlayerRequestChangeLandRangeBeforeEvent{player, land};
    ll::event::EventBus::getInstance().publish(requestEvent);
    if (requestEvent.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(localeCode));
    }

    if (auto res = impl->applyResizeSettlement(player, *settlement); !res) {
        return res;
    }

    if (!land->_setAABB(newRange)) {
        impl->revertResizeSettlement(player, *settlement);
        return ll::makeStringError("操作失败，当前领地无法调整大小"_trl(localeCode));
    }
    impl->mRegistry.refreshLandRange(land);
    land->setLastOriginalPurchasePrice(settlement->newTotalPrice);

    // TODO: LandResizedEvent 不应依赖玩家操作流程，后续补充独立的事件编排
    ll::event::EventBus::getInstance().publish(event::LandResizedEvent{land, newRange});
    ll::event::EventBus::getInstance().publish(event::PlayerRequestChangeLandRangeAfterEvent{player, land});
    return {};
}

ll::Expected<> LandService::deleteLand(Player& player, std::shared_ptr<Land> land, LandRemovalPolicy policy) {
    auto settlement = LandPolicy::validateDelete(impl->mRegistry, impl->mPrice, player, land, policy);
    if (!settlement) {
        return ll::forwardError(settlement.error());
    }

    auto event = event::PlayerDeleteLandBeforeEvent{player, land};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    // 先退款再删除，删除失败则撤销退款，避免领地已删但退款失败
    if (settlement->amount > 0) {
        if (auto res = impl->applyRefundSettlement(land, *settlement, player.getLocaleCode()); !res) {
            return res;
        }
    }

    if (auto res = impl->deleteLandByPolicy(player, land, policy); !res) {
        if (settlement->amount > 0) {
            if (auto revert = impl->revertRefundSettlement(*settlement); !revert) {
                // TODO: 退款已成功但删除失败且回滚失败，领地保留且钱已退，后续处理方案待定
                res.error().join(std::move(revert.error()));
            }
        }
        return res;
    }
    return {};
}

ll::Expected<> LandService::setLandName(Player& player, std::shared_ptr<Land> const& land, std::string name) {
    auto localeCode = player.getLocaleCode();
    if (auto res = LandPolicy::validateSetName(impl->mRegistry, player, land, name); !res) {
        return res;
    }

    auto event = event::PlayerChangeLandNameBeforeEvent{player, land, name};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(localeCode));
    }

    land->setName(name);
    ll::event::EventBus::getInstance().publish(event::PlayerChangeLandNameAfterEvent{player, land, name});
    return {};
}

ll::Expected<>
LandService::setLandPermTable(Player& player, std::shared_ptr<Land> const& land, LandPermTable const& permTable) {
    if (auto res = LandPolicy::validateSetPermTable(impl->mRegistry, player, land); !res) {
        return res;
    }
    land->setPermTable(permTable);
    return {};
}

ll::Expected<> LandService::setLandTeleportPos(Player& player, std::shared_ptr<Land> const& land, Vec3 point) {
    if (auto res = LandPolicy::validateSetTeleportPos(impl->mRegistry, player, land, point); !res) {
        return res;
    }
    if (!land->setTeleportPos(LandPos::make(point))) {
        return ll::makeStringError("设置传送点失败"_trl(player.getLocaleCode()));
    }
    return {};
}

ll::Expected<> LandService::setLandOwnerless(Player& player, std::shared_ptr<Land> const& land) {
    auto settlement = LandPolicy::validateSetOwnerless(impl->mRegistry, impl->mPrice, player, land);
    if (!settlement) {
        return ll::forwardError(settlement.error());
    }

    auto event = event::PlayerTransferLandBeforeEvent{player, land, mce::UUID::EMPTY()};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(player.getLocaleCode()));
    }

    if (settlement->amount > 0) {
        if (auto res = impl->applyRefundSettlement(land, *settlement, player.getLocaleCode()); !res) {
            return res;
        }
    }

    if (!ConfigProvider::getOwnerlessConfig().keepMembersWhenSetOwnerless) {
        land->clearMembers();
    }
    land->setOwner(mce::UUID::EMPTY());
    land->setLastOriginalPurchasePrice(0);

    ll::event::EventBus::getInstance().publish(event::PlayerTransferLandAfterEvent{player, land, mce::UUID::EMPTY()});
    return {};
}

ll::Expected<> LandService::transferLand(Player& player, std::shared_ptr<Land> const& land, Player& target) {
    return transferLand(player, land, target.getUuid());
}

ll::Expected<> LandService::transferLand(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target) {
    auto localeCode = player.getLocaleCode();
    if (auto res = LandPolicy::validateTransfer(impl->mRegistry, player, land, target); !res) {
        return res;
    }

    auto event = event::PlayerTransferLandBeforeEvent{player, land, target};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(localeCode));
    }

    land->setOwner(target);
    ll::event::EventBus::getInstance().publish(event::PlayerTransferLandAfterEvent{player, land, target});
    return {};
}

ll::Expected<> LandService::addMember(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target) {
    auto localeCode = player.getLocaleCode();
    if (auto res = LandPolicy::validateAddMember(impl->mRegistry, player, land, target); !res) {
        return res;
    }

    auto event = event::PlayerChangeLandMemberBeforeEvent{player, land, target, true};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(localeCode));
    }

    if (!land->addLandMember(target)) {
        return ll::makeStringError("操作失败，添加领地成员失败"_trl(localeCode));
    }
    ll::event::EventBus::getInstance().publish(event::PlayerChangeLandMemberAfterEvent{player, land, target, true});
    return {};
}

ll::Expected<> LandService::removeMember(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target) {
    auto localeCode = player.getLocaleCode();
    if (auto res = LandPolicy::validateRemoveMember(impl->mRegistry, player, land, target); !res) {
        return res;
    }

    auto event = event::PlayerChangeLandMemberBeforeEvent{player, land, target, false};
    ll::event::EventBus::getInstance().publish(event);
    if (event.isCancelled()) {
        return ll::makeStringError("操作失败，请求被取消"_trl(localeCode));
    }

    if (!land->removeLandMember(target)) {
        return ll::makeStringError("操作失败，移除领地成员失败"_trl(localeCode));
    }
    ll::event::EventBus::getInstance().publish(event::PlayerChangeLandMemberAfterEvent{player, land, target, false});
    return {};
}

} // namespace land::service
