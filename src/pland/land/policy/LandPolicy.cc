#include "pland/land/policy/LandPolicy.h"

#include "pland/enums/LandRemovalPolicy.h"
#include "pland/enums/LeaseState.h"
#include "pland/land/Config.h"
#include "pland/land/Land.h"
#include "pland/land/repo/LandRegistry.h"
#include "pland/land/validator/LandCreateValidator.h"
#include "pland/land/validator/StringValidator.h"
#include "pland/service/LandHierarchyService.h"
#include "pland/service/LandPriceService.h"
#include "pland/utils/TimeUtils.h"

#include "ll/api/i18n/I18n.h"
#include "ll/api/service/Bedrock.h"

#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

namespace land {

ll::Expected<> LandPolicy::validateManage(
    LandRegistry&                registry,
    mce::UUID const&             uuid,
    std::shared_ptr<Land> const& land,
    std::string_view             locale
) {
    if (!land) {
        return ll::makeStringError("操作失败，领地不存在"_trl(locale));
    }
    if (land->isOwner(uuid) || registry.isOperator(uuid)) {
        return {};
    }
    if (land->isOwnerless()) {
        return ll::makeStringError("无主领地仅允许领地管理员管理"_trl(locale));
    }
    return ll::makeStringError("操作失败，您不是领地主人"_trl(locale));
}

ll::Expected<LandRole>
LandPolicy::resolveRole(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land) {
    if (!land) {
        return ll::makeStringError("操作失败，领地不存在"_tr());
    }
    if (registry.isOperator(uuid)) {
        return LandRole::Admin;
    }
    if (land->isOwnerless() || land->isLeaseFrozen()) {
        return LandRole::Actor;
    }
    if (land->isOwner(uuid)) {
        return LandRole::Owner;
    }
    if (land->isMember(uuid)) {
        return LandRole::Member;
    }
    return LandRole::Actor;
}

ll::Expected<> LandPolicy::validateOperable(Player& player, std::shared_ptr<Land> const& land, LandRegistry& registry) {
    auto locale = player.getLocaleCode();
    if (auto res = validateManage(registry, player.getUuid(), land, locale); !res) {
        return res;
    }
    if (!registry.isOperator(player.getUuid()) && land->isLeased() && !land->isLeaseActive()) {
        return ll::makeStringError("当前领地状态不允许此操作"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateCreateOrdinary(Player& player, bool is3D, LandRegistry& registry) {
    auto locale = player.getLocaleCode();
    if (!ConfigProvider::isDimensionAllowedForPurchase(player.getDimensionId())) {
        return ll::makeStringError("你所在的维度无法购买领地"_trl(locale));
    }
    if (!ConfigProvider::isPurchaseModeEnabled(is3D)) {
        return ll::makeStringError("当前领地类型未启用，请联系管理员"_trl(locale));
    }
    return LandCreateValidator::ensurePlayerLandCountNotExceeded(registry, player.getUuid(), locale);
}

ll::Expected<>
LandPolicy::validateCreateOrdinary(Player& player, std::shared_ptr<Land> const& land, LandRegistry& registry) {
    return validateCreateOrdinary(player, land->is3D(), registry).and_then([&]() {
        return LandCreateValidator::validateCreateOrdinaryLand(registry, player, land);
    });
}

ll::Expected<>
LandPolicy::validateCreateSub(Player& player, std::shared_ptr<Land> const& parent, LandRegistry& registry) {
    auto locale = player.getLocaleCode();
    return validateManage(registry, player.getUuid(), parent, locale)
        .and_then([&]() -> ll::Expected<> {
            if (!ConfigProvider::isSubLandEnabled()) {
                return ll::makeStringError("子领地功能未启用"_trl(locale));
            }
            return {};
        })
        .and_then([&]() -> ll::Expected<> {
            if (!ConfigProvider::isDimensionAllowedForPurchase(parent->getDimensionId())) {
                return ll::makeStringError("你所在的维度无法购买领地"_trl(locale));
            }
            return {};
        })
        .and_then([&]() -> ll::Expected<> {
            if (!parent->isBought()) {
                return ll::makeStringError("租赁领地暂不支持创建子领地"_trl(locale));
            }
            // 无主领地派生子领地仅管理员可操作，仅检查直接父领地，不限制整棵树
            if (parent->isOwnerless() && !registry.isOperator(player.getUuid())) {
                return ll::makeStringError("无主领地仅允许管理员创建子领地"_trl(locale));
            }
            return {};
        })
        .and_then([&]() -> ll::Expected<> {
            if (!parent->canCreateSubLand()) {
                return ll::makeStringError("操作失败，当前领地无法继续创建子领地"_trl(locale));
            }
            return {};
        })
        .and_then([&]() {
            return LandCreateValidator::ensurePlayerLandCountNotExceeded(registry, player.getUuid(), locale);
        });
}

ll::Expected<> LandPolicy::validateCreateSub(
    Player&                        player,
    std::shared_ptr<Land> const&   parent,
    LandAABB const&                range,
    LandRegistry&                  registry,
    service::LandHierarchyService& hierarchy
) {
    return validateCreateSub(player, parent, registry).and_then([&]() {
        return LandCreateValidator::validateCreateSubLand(player, parent, range, registry, hierarchy);
    });
}

ll::Expected<> LandPolicy::validateResize(Player& player, std::shared_ptr<Land> const& land, LandRegistry& registry) {
    auto locale = player.getLocaleCode();
    if (auto res = validateManage(registry, player.getUuid(), land, locale); !res) {
        return res;
    }
    if (!land->isOrdinaryLand()) {
        return ll::makeStringError("操作失败，当前领地无法调整大小"_trl(locale));
    }
    if (land->isLeased()) {
        return ll::makeStringError("租赁领地暂不支持调整范围"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateResize(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    LandAABB const&              newRange,
    LandRegistry&                registry
) {
    return validateResize(player, land, registry).and_then([&]() {
        return LandCreateValidator::validateChangeLandRange(registry, land, newRange, player.getLocaleCode());
    });
}

ll::Expected<LandRefundSettlement> LandPolicy::validateDelete(
    Player&                        player,
    std::shared_ptr<Land> const&   land,
    LandRemovalPolicy              policy,
    LandRegistry&                  registry,
    service::LandHierarchyService& hierarchy,
    service::LandPriceService&     price
) {
    auto locale = player.getLocaleCode();
    if (auto res = validateOperable(player, land, registry); !res) {
        return ll::forwardError(res.error());
    }

    bool const hierarchical = policy == LandRemovalPolicy::Recursive || policy == LandRemovalPolicy::PromoteChildren
                           || policy == LandRemovalPolicy::TransferChildren;
    if (hierarchical && !land->isBought()) {
        return ll::makeStringError("租赁领地不支持此操作"_trl(locale));
    }

    bool valid = false;
    switch (policy) {
    case LandRemovalPolicy::CurrentOnly:
        valid = land->isOrdinaryLand() || land->isSubLand();
        break;
    case LandRemovalPolicy::Recursive:
        valid = land->isParentLand() || land->isMixLand();
        break;
    case LandRemovalPolicy::PromoteChildren:
        valid = land->isParentLand();
        break;
    case LandRemovalPolicy::TransferChildren:
        valid = land->isMixLand();
        break;
    }
    if (!valid) {
        return ll::makeStringError("该领地无法删除, 指定的删除策略不合法"_trl(locale));
    }

    if ((policy == LandRemovalPolicy::Recursive || policy == LandRemovalPolicy::TransferChildren)
        && !registry.isOperator(player.getUuid())) {
        for (auto const& descendant : hierarchy.getDescendants(land)) {
            if (descendant->isOwnerless()) {
                return ll::makeStringError("下属包含无主领地，请联系领地管理员操作"_trl(locale));
            }
        }
    }

    if (land->isLeased()) {
        return LandRefundSettlement{};
    }
    return validateRefund(land, policy == LandRemovalPolicy::Recursive, price, locale);
}

ll::Expected<LandRefundSettlement> LandPolicy::validateSetOwnerless(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    LandRegistry&                registry,
    service::LandPriceService&   price
) {
    auto locale = player.getLocaleCode();
    if (auto res = validateManage(registry, player.getUuid(), land, locale); !res) {
        return ll::forwardError(res.error());
    }

    auto const& conf = ConfigProvider::getOwnerlessConfig();
    if (!conf.enabled) {
        return ll::makeStringError("无主领地功能未启用"_trl(locale));
    }
    if (!conf.allowSetOwnerlessByOwner && !registry.isOperator(player.getUuid())) {
        return ll::makeStringError("仅领地管理员可以执行此操作"_trl(locale));
    }
    if (land->isOwnerless()) {
        return ll::makeStringError("该领地已经是无主领地"_trl(locale));
    }
    if (land->isLeased()) {
        return ll::makeStringError("租赁领地需先买断后才能转为无主领地"_trl(locale));
    }
    // 树中间和树末尾的领地不能转为无主，避免无主状态与层级归属冲突
    if (!land->isOrdinaryLand()) {
        return ll::makeStringError("非普通领地不能转为无主领地"_trl(locale));
    }

    if (!land->isPlayerOwned()) {
        return LandRefundSettlement{};
    }
    return validateRefund(land, false, price, locale);
}

ll::Expected<> LandPolicy::validateTransfer(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    mce::UUID const&             target,
    LandRegistry&                registry
) {
    auto locale = player.getLocaleCode();
    if (auto res = validateOperable(player, land, registry); !res) {
        return res;
    }
    // 系统领地只能由管理员决定归属
    if (land->isSystemOwned() && !registry.isOperator(player.getUuid())) {
        return ll::makeStringError("仅领地管理员可以执行此操作"_trl(locale));
    }
    if (target == mce::UUID::EMPTY() || target == SYSTEM_ACCOUNT_UUID) {
        return ll::makeStringError("请选择有效的玩家作为领地主"_trl(locale));
    }
    auto const playerUuid = player.getUuid();
    auto const isOperator = registry.isOperator(playerUuid);
    if (!isOperator && playerUuid == target) {
        return ll::makeStringError("不能将领地转让给自己, 左手倒右手哦!"_trl(locale));
    }
    return LandCreateValidator::ensurePlayerLandCountNotExceeded(registry, target, locale);
}

ll::Expected<> LandPolicy::validateAddMember(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    mce::UUID const&             target,
    LandRegistry&                registry
) {
    auto locale = player.getLocaleCode();
    if (auto res = validateOperable(player, land, registry); !res) {
        return res;
    }
    if (!land->isPlayerOwned()) {
        return ll::makeStringError("无主领地不能添加成员，请先设置领地主"_trl(locale));
    }
    if (target == mce::UUID::EMPTY() || target == SYSTEM_ACCOUNT_UUID) {
        return ll::makeStringError("请选择有效的玩家作为成员"_trl(locale));
    }
    if (land->isOwner(target)) {
        return ll::makeStringError("操作失败，领地主人不能被添加为成员"_trl(locale));
    }
    if (land->isMember(target)) {
        return ll::makeStringError("操作失败，该玩家已经是领地成员"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateRemoveMember(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    mce::UUID const&             target,
    LandRegistry&                registry
) {
    auto locale = player.getLocaleCode();
    if (auto res = validateOperable(player, land, registry); !res) {
        return res;
    }
    if (!land->isMember(target)) {
        return ll::makeStringError("操作失败，该玩家不是领地成员"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateSetName(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    std::string_view             name,
    LandRegistry&                registry
) {
    auto locale = player.getLocaleCode();
    if (auto res = validateOperable(player, land, registry); !res) {
        return res;
    }
    auto const& rule = ConfigProvider::getConstraintsConfig().nameRule;
    return StringValidator::validate(name, "领地名称"_trl(locale), rule.minLen, rule.maxLen, rule.allowNewline, locale);
}

ll::Expected<>
LandPolicy::validateSetPermTable(Player& player, std::shared_ptr<Land> const& land, LandRegistry& registry) {
    return validateOperable(player, land, registry);
}

ll::Expected<> LandPolicy::validateSetTeleportPos(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    Vec3 const&                  point,
    LandRegistry&                registry
) {
    auto locale = player.getLocaleCode();
    if (auto res = validateOperable(player, land, registry); !res) {
        return res;
    }
    if (!land->getAABB().hasPos(point)) {
        return ll::makeStringError("设置传送点失败，传送点不在领地范围内"_trl(locale));
    }
    return {};
}

ll::Expected<LandRefundSettlement> LandPolicy::validateRefund(
    std::shared_ptr<Land> const& land,
    bool                         recursive,
    service::LandPriceService&   price,
    std::string_view             locale
) {
    if (land->isLeased()) {
        return ll::makeStringError("租赁领地不支持退款"_trl(locale));
    }
    switch (land->getOwnershipKind()) {
    case LandOwnershipKind::Player:
        break;
    case LandOwnershipKind::PendingMigration:
        return ll::makeStringError("领地主人数据待迁移，无法退款，请等主人上线后再操作"_trl(locale));
    case LandOwnershipKind::System:
        return ll::makeStringError("系统领地没有有效的主人接受退款，无法执行退款"_trl(locale));
    case LandOwnershipKind::Ownerless:
        return ll::makeStringError("无主领地没有有效的主人接受退款，无法执行退款"_trl(locale));
    }

    auto const& owner = land->getOwner();
    auto        level = ll::service::getLevel();
    if (!level || !level->getPlayer(owner)) {
        return ll::makeStringError("领地主人不在线，无法退款"_trl(locale));
    }

    LandRefundSettlement settlement{owner, 0};
    if (!recursive && land->getLastOriginalPurchasePrice() <= 0) {
        return settlement;
    }
    // TODO:
    // 递归退款汇总整棵子树价值后只退给根领地主人，子领地转让后再新建子领地可能出现主人与付款人不同，后续研究按人退款
    settlement.amount = recursive ? price.getRefundAmountRecursively(land) : price.getRefundAmount(land);
    return settlement;
}

ll::Expected<> LandPolicy::validateLeasedLand(std::shared_ptr<Land> const& land, std::string_view locale) {
    if (!land) {
        return ll::makeStringError("操作失败，领地不存在"_trl(locale));
    }
    if (!land->isLeased()) {
        return ll::makeStringError("当前领地不是租赁模式"_trl(locale));
    }
    if (!land->isOrdinaryLand()) {
        return ll::makeStringError("租赁领地存在非法的层级关系"_trl(locale));
    }
    if (land->getLeaseState() == LeaseState::None) {
        return ll::makeStringError("租赁领地状态异常"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateLeaseDuration(int days, std::string_view locale) {
    auto const& duration = ConfigProvider::getLeasingConfig().duration;
    if (days < duration.minPeriod || days > duration.maxPeriod) {
        return ll::makeStringError("租赁天数不合法"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateRenewDuration(int days, std::string_view locale) {
    auto const& duration = ConfigProvider::getLeasingConfig().duration;
    if (days < duration.minPeriod || days > duration.maxPeriod) {
        return ll::makeStringError("续租天数不合法"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateCreateLeasedLand(
    Player&                      player,
    std::shared_ptr<Land> const& land,
    int                          days,
    LandRegistry&                registry
) {
    auto locale = player.getLocaleCode();
    if (!ConfigProvider::isLeasingEnabled()) {
        return ll::makeStringError("租赁模式未启用"_trl(locale));
    }
    if (!ConfigProvider::isDimensionAllowedForLeasing(land->getDimensionId())) {
        return ll::makeStringError("你所在的维度无法租赁领地"_trl(locale));
    }
    auto const& leasing     = ConfigProvider::getLeasingConfig();
    bool const  modeEnabled = land->is3D() ? leasing.mode3D.enabled : leasing.mode2D.enabled;
    if (!modeEnabled) {
        return ll::makeStringError("当前领地类型未启用，请联系管理员"_trl(locale));
    }
    if (auto res = validateLeaseDuration(days, locale); !res) {
        return res;
    }
    if (auto res = LandCreateValidator::ensurePlayerLandCountNotExceeded(registry, player.getUuid(), locale); !res) {
        return res;
    }
    if (auto res =
            LandCreateValidator::ensureLandRangeIsLegal(land->getAABB(), land->getDimensionId(), land->is3D(), locale);
        !res) {
        return res;
    }
    if (auto res = LandCreateValidator::ensureLandNotInForbiddenRange(land->getAABB(), land->getDimensionId(), locale);
        !res) {
        return res;
    }
    return LandCreateValidator::ensureNoLandRangeConflict(registry, land, std::nullopt, locale);
}

ll::Expected<>
LandPolicy::validateRenewLease(Player& player, std::shared_ptr<Land> const& land, int days, LandRegistry& registry) {
    auto locale = player.getLocaleCode();
    if (auto res = validateLeasedLand(land, locale); !res) {
        return res;
    }
    if (land->isLeaseExpired()) {
        return ll::makeStringError("领地已过期，无法续租"_trl(locale));
    }
    if (auto res = validateRenewDuration(days, locale); !res) {
        return res;
    }
    return validateManage(registry, player.getUuid(), land, locale);
}

ll::Expected<> LandPolicy::validateFreezeLease(std::shared_ptr<Land> const& land, std::string_view locale) {
    if (auto res = validateLeasedLand(land, locale); !res) {
        return res;
    }
    if (!land->isLeaseActive()) {
        return ll::makeStringError("只有正常状态的租赁领地才能被冻结"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateRecycleLease(std::shared_ptr<Land> const& land, std::string_view locale) {
    return validateLeasedLand(land, locale);
}

ll::Expected<>
LandPolicy::validateLeaseStartAt(std::shared_ptr<Land> const& land, time_t startAt, std::string_view locale) {
    if (auto res = validateLeasedLand(land, locale); !res) {
        return res;
    }
    if (!time_utils::ensureTimestamp(startAt)) {
        return ll::makeStringError("无效的时间戳"_trl(locale));
    }
    if (startAt >= land->getLeaseEndAt()) {
        return ll::makeStringError("租赁开始时间必须早于结束时间"_trl(locale));
    }
    return {};
}

ll::Expected<>
LandPolicy::validateLeaseEndAt(std::shared_ptr<Land> const& land, time_t endAt, std::string_view locale) {
    if (auto res = validateLeasedLand(land, locale); !res) {
        return res;
    }
    if (!time_utils::ensureTimestamp(endAt)) {
        return ll::makeStringError("无效的时间戳"_trl(locale));
    }
    if (endAt <= land->getLeaseStartAt()) {
        return ll::makeStringError("租赁结束时间必须晚于开始时间"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateToBought(
    LandRegistry&                registry,
    mce::UUID const&             uuid,
    std::shared_ptr<Land> const& land,
    std::string_view             locale
) {
    if (auto res = validateLeasedLand(land, locale); !res) {
        return res;
    }
    // 租赁转买断仅管理员可用
    if (!registry.isOperator(uuid)) {
        return ll::makeStringError("仅领地管理员可以执行此操作"_trl(locale));
    }
    if (land->getOwnershipKind() == LandOwnershipKind::PendingMigration) {
        return ll::makeStringError("待迁移领地不能转换"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateToLeased(
    LandRegistry&                registry,
    mce::UUID const&             uuid,
    std::shared_ptr<Land> const& land,
    int                          days,
    std::string_view             locale
) {
    if (!land) {
        return ll::makeStringError("操作失败，领地不存在"_trl(locale));
    }
    // 买断转租赁仅管理员可用
    if (!registry.isOperator(uuid)) {
        return ll::makeStringError("仅领地管理员可以执行此操作"_trl(locale));
    }
    if (!ConfigProvider::isLeasingEnabled()) {
        return ll::makeStringError("租赁模式未启用"_trl(locale));
    }
    // 转租赁要求领地为玩家持有，必须是有效的租赁人
    switch (land->getOwnershipKind()) {
    case LandOwnershipKind::Player:
        break;
    case LandOwnershipKind::PendingMigration:
        return ll::makeStringError("待迁移领地不能转换"_trl(locale));
    case LandOwnershipKind::Ownerless:
        return ll::makeStringError("无主领地不能转为租赁领地，请先设置领地主"_trl(locale));
    case LandOwnershipKind::System:
        return ll::makeStringError("系统领地不能转为租赁领地"_trl(locale));
    }
    if (land->isLeased()) {
        return ll::makeStringError("该领地已经是租赁领地"_trl(locale));
    }
    if (!land->isOrdinaryLand()) {
        return ll::makeStringError("只有普通领地可以转为租赁领地"_trl(locale));
    }
    if (!ConfigProvider::isDimensionAllowedForLeasing(land->getDimensionId())) {
        return ll::makeStringError("你所在的维度无法租赁领地"_trl(locale));
    }
    auto const& leasing     = ConfigProvider::getLeasingConfig();
    bool const  modeEnabled = land->is3D() ? leasing.mode3D.enabled : leasing.mode2D.enabled;
    if (!modeEnabled) {
        return ll::makeStringError("当前领地类型未启用，请联系管理员"_trl(locale));
    }
    return validateLeaseDuration(days, locale);
}

ll::Expected<> LandPolicy::validateCleanExpiredDays(int daysOverdue, std::string_view locale) {
    if (daysOverdue < 0) {
        return ll::makeStringError("过期天数必须为非负整数"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateBoughtLand(std::shared_ptr<Land> const& land, std::string_view locale) {
    if (!land) {
        return ll::makeStringError("操作失败，领地不存在"_trl(locale));
    }
    if (!land->isBought()) {
        return ll::makeStringError("租赁领地不支持此操作"_trl(locale));
    }
    return {};
}

ll::Expected<> LandPolicy::validateSubLandRelation(
    std::shared_ptr<Land> const&   parent,
    std::shared_ptr<Land> const&   sub,
    service::LandHierarchyService& hierarchy,
    std::string_view               locale
) {
    if (!parent || !sub) {
        return ll::makeStringError("操作失败，领地不存在"_trl(locale));
    }
    if (!parent->isBought() || !sub->isBought()) {
        return ll::makeStringError("租赁领地不支持此操作"_trl(locale));
    }
    if (!sub->isOrdinaryLand()) {
        return ll::makeStringError("子领地必须是普通领地"_trl(locale));
    }
    if (!sub->is3D()) {
        return ll::makeStringError("子领地必须是3D领地"_trl(locale));
    }
    if (parent->getDimensionId() != sub->getDimensionId()) {
        return ll::makeStringError("子领地必须与父领地位于同一维度"_trl(locale));
    }
    if (auto res = LandCreateValidator::ensureLandRangeIsLegal(sub->getAABB(), sub->getDimensionId(), true, locale);
        !res) {
        return res;
    }
    return LandCreateValidator::ensureSubLandPositionIsLegal(hierarchy, parent, sub->getAABB(), locale);
}

} // namespace land
