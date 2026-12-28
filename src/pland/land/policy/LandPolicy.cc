#include "pland/land/policy/LandPolicy.h"

#include "pland/enums/LandRemovalPolicy.h"
#include "pland/enums/LeaseState.h"
#include "pland/land/Config.h"
#include "pland/land/Land.h"
#include "pland/land/LandHierarchy.h"
#include "pland/land/policy/LandPolicyError.h"
#include "pland/land/repo/LandRegistry.h"
#include "pland/land/validator/LandCreateValidator.h"
#include "pland/land/validator/StringValidator.h"
#include "pland/service/LandPriceService.h"
#include "pland/utils/TimeUtils.h"

#include "ll/api/i18n/I18n.h"

#include "mc/platform/UUID.h"
#include "mc/world/actor/player/Player.h"

namespace land {

namespace {

ll::Expected<> validateOrdinaryCreateConfig(LandDimid dimid, bool is3D) {
    if (!ConfigProvider::isDimensionAllowedForPurchase(dimid)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::DimensionNotAllowedForPurchase);
    }
    if (!ConfigProvider::isPurchaseModeEnabled(is3D)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandTypeNotEnabled);
    }
    return {};
}

ll::Expected<>
validateSubCreateConfig(mce::UUID const& playerUuid, std::shared_ptr<Land> const& parent, LandRegistry& registry) {
    return LandPolicy::validateManage(registry, playerUuid, parent)
        .and_then([&]() -> ll::Expected<> {
            if (!ConfigProvider::isSubLandEnabled()) {
                return ll::makeError<LandPolicyError>(LandPolicyErrorCode::SubLandDisabled);
            }
            return {};
        })
        .and_then([&]() -> ll::Expected<> {
            if (!ConfigProvider::isDimensionAllowedForPurchase(parent->getDimensionId())) {
                return ll::makeError<LandPolicyError>(LandPolicyErrorCode::DimensionNotAllowedForPurchase);
            }
            return {};
        })
        .and_then([&]() -> ll::Expected<> {
            if (!parent->isBought()) {
                return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasedLandCannotCreateSub);
            }
            // 无主领地派生子领地仅管理员可操作，仅检查直接父领地，不限制整棵树
            if (parent->isOwnerless() && !registry.isOperator(playerUuid)) {
                return ll::makeError<LandPolicyError>(LandPolicyErrorCode::OwnerlessSubRequiresAdmin);
            }
            return {};
        })
        .and_then([&]() -> ll::Expected<> {
            if (!parent->canCreateSubLand()) {
                return ll::makeError<LandPolicyError>(LandPolicyErrorCode::CannotCreateMoreSubLand);
            }
            return {};
        });
}

ll::Expected<> validateCreateLandOwner(std::shared_ptr<Land> const& land) {
    if (!land->isPlayerOwned() || land->getOwner() == mce::UUID::EMPTY() || !mce::UUID::canParse(land->getRawOwner())) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidLandOwner);
    }
    return {};
}

ll::Expected<> validateLeasingMode(std::shared_ptr<Land> const& land) {
    if (!ConfigProvider::isDimensionAllowedForLeasing(land->getDimensionId())) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::DimensionNotAllowedForLeasing);
    }
    auto const& leasing     = ConfigProvider::getLeasingConfig();
    bool const  modeEnabled = land->is3D() ? leasing.mode3D.enabled : leasing.mode2D.enabled;
    if (!modeEnabled) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandTypeNotEnabled);
    }
    return {};
}

} // namespace

ll::Expected<>
LandPolicy::validateManage(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land) {
    if (!land) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandNotFound);
    }
    if (land->isOwner(uuid) || registry.isOperator(uuid)) {
        return {};
    }
    if (land->isOwnerless()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::OwnerlessRequiresAdmin);
    }
    return ll::makeError<LandPolicyError>(LandPolicyErrorCode::NotOwner);
}

ll::Expected<LandRole>
LandPolicy::resolveRole(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land) {
    if (!land) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandNotFound);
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

ll::Expected<> LandPolicy::validateOperable(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land) {
    if (auto res = validateManage(registry, player.getUuid(), land); !res) {
        return res;
    }
    if (!registry.isOperator(player.getUuid()) && land->isLeased() && !land->isLeaseActive()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandStateNotOperable);
    }
    return {};
}

ll::Expected<> LandPolicy::validatePlayerLandCount(LandRegistry& registry, mce::UUID const& uuid, bool adminExempt) {
    auto const  count = static_cast<int>(registry.getLands(uuid).size());
    auto const& conf  = ConfigProvider::getConstraintsConfig();

    if ((!adminExempt || !registry.isOperator(uuid)) && count >= conf.maxLandsPerPlayer) {
        return ll::makeError<LandPolicyError>(
            LandPolicyErrorCode::PlayerLandCountExceeded,
            LandPolicyError::PlayerLandCount{count, conf.maxLandsPerPlayer}
        );
    }
    return {};
}

ll::Expected<> LandPolicy::validateCreateOrdinary(LandRegistry& registry, Player& player, bool is3D) {
    return validateOrdinaryCreateConfig(player.getDimensionId(), is3D).and_then([&]() {
        return validatePlayerLandCount(registry, player.getUuid());
    });
}

ll::Expected<> LandPolicy::validateCreateOrdinary(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    if (!land) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandNotFound);
    }
    return validateCreateLandOwner(land)
        .and_then([&]() { return validateOrdinaryCreateConfig(land->getDimensionId(), land->is3D()); })
        .and_then([&]() { return validatePlayerLandCount(registry, land->getOwner()); })
        .and_then([&]() { return LandCreateValidator::validateCreateOrdinary(registry, land); });
}

ll::Expected<>
LandPolicy::validateCreateSub(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& parent) {
    return validateSubCreateConfig(player.getUuid(), parent, registry).and_then([&]() {
        return validatePlayerLandCount(registry, player.getUuid());
    });
}

ll::Expected<> LandPolicy::validateCreateSub(
    LandRegistry&                registry,
    mce::UUID const&             playerUuid,
    std::shared_ptr<Land> const& parent,
    std::shared_ptr<Land> const& sub
) {
    if (!parent || !sub) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandNotFound);
    }
    return validateSubCreateConfig(playerUuid, parent, registry)
        .and_then([&]() -> ll::Expected<> {
            if (sub->isPlayerOwned()) {
                return validatePlayerLandCount(registry, sub->getOwner());
            }
            return {};
        })
        .and_then([&]() { return validateSubLandRelation(parent, sub); })
        .and_then([&]() { return LandCreateValidator::validateCreateSub(registry, parent, sub->getAABB()); });
}

ll::Expected<> LandPolicy::validateResize(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land) {
    if (auto res = validateManage(registry, player.getUuid(), land); !res) {
        return res;
    }
    if (!land->isOrdinaryLand()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::CannotResizeLand);
    }
    if (land->isLeased()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasedLandCannotResize);
    }
    return {};
}

ll::Expected<> LandPolicy::validateResize(
    LandRegistry&                registry,
    Player&                      player,
    std::shared_ptr<Land> const& land,
    LandAABB const&              newRange
) {
    return validateResize(registry, player, land).and_then([&]() {
        return LandCreateValidator::validateChangeRange(registry, land, newRange);
    });
}

ll::Expected<LandRefundSettlement> LandPolicy::validateDelete(
    LandRegistry&                registry,
    service::LandPriceService&   price,
    Player&                      player,
    std::shared_ptr<Land> const& land,
    LandRemovalPolicy            policy
) {
    if (auto res = validateOperable(registry, player, land); !res) {
        return ll::forwardError(res.error());
    }

    bool const hierarchical = policy == LandRemovalPolicy::Recursive || policy == LandRemovalPolicy::PromoteChildren
                           || policy == LandRemovalPolicy::TransferChildren;
    if (hierarchical && !land->isBought()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasedLandUnsupported);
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
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidRemovalPolicy);
    }

    if ((policy == LandRemovalPolicy::Recursive || policy == LandRemovalPolicy::TransferChildren)
        && !registry.isOperator(player.getUuid())) {
        for (auto const& descendant : LandHierarchy::iterateDescendants(registry, land)) {
            if (descendant->isOwnerless()) {
                return ll::makeError<LandPolicyError>(LandPolicyErrorCode::DescendantContainsOwnerless);
            }
        }
    }

    if (land->isLeased()) {
        return LandRefundSettlement{};
    }
    return validateRefund(price, land, policy == LandRemovalPolicy::Recursive);
}

ll::Expected<LandRefundSettlement> LandPolicy::validateSetOwnerless(
    LandRegistry&                registry,
    service::LandPriceService&   price,
    Player&                      player,
    std::shared_ptr<Land> const& land
) {
    if (auto res = validateManage(registry, player.getUuid(), land); !res) {
        return ll::forwardError(res.error());
    }

    auto const& conf = ConfigProvider::getOwnerlessConfig();
    if (!conf.enabled) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::OwnerlessFeatureDisabled);
    }
    if (!conf.allowSetOwnerlessByOwner && !registry.isOperator(player.getUuid())) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::AdminOnly);
    }
    if (land->isOwnerless()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::AlreadyOwnerless);
    }
    if (land->isLeased()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasedCannotSetOwnerless);
    }
    // 树中间和树末尾的领地不能转为无主，避免无主状态与层级归属冲突
    if (!land->isOrdinaryLand()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::NonOrdinaryCannotSetOwnerless);
    }

    if (!land->isPlayerOwned()) {
        return LandRefundSettlement{};
    }
    return validateRefund(price, land, false);
}

ll::Expected<> LandPolicy::validateTransfer(
    LandRegistry&                registry,
    Player&                      player,
    std::shared_ptr<Land> const& land,
    mce::UUID const&             target
) {
    if (auto res = validateOperable(registry, player, land); !res) {
        return res;
    }
    // 系统领地只能由管理员决定归属
    if (land->isSystemOwned() && !registry.isOperator(player.getUuid())) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::AdminOnly);
    }
    if (target == mce::UUID::EMPTY() || target == SYSTEM_ACCOUNT_UUID) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidTargetOwner);
    }
    auto const playerUuid = player.getUuid();
    auto const isOperator = registry.isOperator(playerUuid);
    if (!isOperator && playerUuid == target) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::CannotTransferToSelf);
    }
    return validatePlayerLandCount(registry, target);
}

ll::Expected<> LandPolicy::validateAddMember(
    LandRegistry&                registry,
    Player&                      player,
    std::shared_ptr<Land> const& land,
    mce::UUID const&             target
) {
    if (auto res = validateOperable(registry, player, land); !res) {
        return res;
    }
    if (!land->isPlayerOwned()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::OwnerlessCannotAddMember);
    }
    if (target == mce::UUID::EMPTY() || target == SYSTEM_ACCOUNT_UUID) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidTargetMember);
    }
    if (land->isOwner(target)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::OwnerCannotBeMember);
    }
    if (land->isMember(target)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::AlreadyMember);
    }
    return {};
}

ll::Expected<> LandPolicy::validateRemoveMember(
    LandRegistry&                registry,
    Player&                      player,
    std::shared_ptr<Land> const& land,
    mce::UUID const&             target
) {
    if (auto res = validateOperable(registry, player, land); !res) {
        return res;
    }
    if (!land->isMember(target)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::NotMember);
    }
    return {};
}

ll::Expected<> LandPolicy::validateSetName(
    LandRegistry&                registry,
    Player&                      player,
    std::shared_ptr<Land> const& land,
    std::string_view             name
) {
    if (auto res = validateOperable(registry, player, land); !res) {
        return res;
    }
    auto const& rule   = ConfigProvider::getConstraintsConfig().nameRule;
    auto        locale = player.getLocaleCode();
    return StringValidator::validate(name, "领地名称"_trl(locale), rule.minLen, rule.maxLen, rule.allowNewline, locale);
}

ll::Expected<>
LandPolicy::validateSetPermTable(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land) {
    return validateOperable(registry, player, land);
}

ll::Expected<> LandPolicy::validateSetTeleportPos(
    LandRegistry&                registry,
    Player&                      player,
    std::shared_ptr<Land> const& land,
    Vec3 const&                  point
) {
    if (auto res = validateOperable(registry, player, land); !res) {
        return res;
    }
    if (!land->getAABB().hasPos(point)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::TeleportOutOfRange);
    }
    return {};
}

ll::Expected<LandRefundSettlement>
LandPolicy::validateRefund(service::LandPriceService& price, std::shared_ptr<Land> const& land, bool recursive) {
    if (land->isLeased()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasedLandCannotRefund);
    }
    switch (land->getOwnershipKind()) {
    case LandOwnershipKind::Player:
        break;
    case LandOwnershipKind::PendingMigration:
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::PendingMigrationCannotRefund);
    case LandOwnershipKind::System:
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::SystemOwnedCannotRefund);
    case LandOwnershipKind::Ownerless:
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::OwnerlessCannotRefund);
    }

    auto const& owner = land->getOwner();

    LandRefundSettlement settlement{owner, 0};
    if (!recursive && land->getLastOriginalPurchasePrice() <= 0) {
        return settlement;
    }
    // TODO:
    // 递归退款汇总整棵子树价值后只结算给根领地主人；子领地可能已转让给其他玩家，
    // 其付款部分会被并入根领地主人的退款，需要研究按人退款
    settlement.amount = recursive ? price.getRefundAmountRecursively(land) : price.getRefundAmount(land);
    return settlement;
}

ll::Expected<> LandPolicy::validateLeasedLand(std::shared_ptr<Land> const& land) {
    if (!land) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandNotFound);
    }
    if (!land->isLeased()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::NotLeasedLand);
    }
    if (!land->isOrdinaryLand()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasedLandInvalidHierarchy);
    }
    if (land->getLeaseState() == LeaseState::None) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidLeaseState);
    }
    return {};
}

ll::Expected<> LandPolicy::validateLeaseDuration(int days) {
    auto const& duration = ConfigProvider::getLeasingConfig().duration;
    if (days < duration.minPeriod || days > duration.maxPeriod) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidLeaseDuration);
    }
    return {};
}

ll::Expected<> LandPolicy::validateRenewDuration(int days) {
    auto const& duration = ConfigProvider::getLeasingConfig().duration;
    if (days < duration.minPeriod || days > duration.maxPeriod) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidRenewDuration);
    }
    return {};
}

ll::Expected<> LandPolicy::validateCreateLeasedLand(
    LandRegistry&                registry,
    Player&                      player,
    std::shared_ptr<Land> const& land,
    int                          days
) {
    if (!ConfigProvider::isLeasingEnabled()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasingDisabled);
    }
    if (auto res = validateLeasingMode(land); !res) {
        return res;
    }
    if (auto res = validateLeaseDuration(days); !res) {
        return res;
    }
    if (auto res = validatePlayerLandCount(registry, player.getUuid()); !res) {
        return res;
    }
    return LandCreateValidator::validateCreateLeased(registry, land);
}

ll::Expected<>
LandPolicy::validateRenewLease(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land, int days) {
    if (auto res = validateLeasedLand(land); !res) {
        return res;
    }
    if (land->isLeaseExpired()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeaseExpiredCannotRenew);
    }
    if (auto res = validateRenewDuration(days); !res) {
        return res;
    }
    return validateManage(registry, player.getUuid(), land);
}

ll::Expected<> LandPolicy::validateFreezeLease(std::shared_ptr<Land> const& land) {
    if (auto res = validateLeasedLand(land); !res) {
        return res;
    }
    if (!land->isLeaseActive()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeaseNotActiveCannotFreeze);
    }
    return {};
}

ll::Expected<> LandPolicy::validateRecycleLease(std::shared_ptr<Land> const& land) { return validateLeasedLand(land); }

ll::Expected<> LandPolicy::validateLeaseStartAt(std::shared_ptr<Land> const& land, time_t startAt) {
    if (auto res = validateLeasedLand(land); !res) {
        return res;
    }
    if (!time_utils::ensureTimestamp(startAt)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidTimestamp);
    }
    if (startAt >= land->getLeaseEndAt()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeaseStartNotBeforeEnd);
    }
    return {};
}

ll::Expected<> LandPolicy::validateLeaseEndAt(std::shared_ptr<Land> const& land, time_t endAt) {
    if (auto res = validateLeasedLand(land); !res) {
        return res;
    }
    if (!time_utils::ensureTimestamp(endAt)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidTimestamp);
    }
    if (endAt <= land->getLeaseStartAt()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeaseEndNotAfterStart);
    }
    return {};
}

ll::Expected<>
LandPolicy::validateToBought(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land) {
    if (auto res = validateLeasedLand(land); !res) {
        return res;
    }
    if (!registry.isOperator(uuid)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::AdminOnly);
    }
    if (land->getOwnershipKind() == LandOwnershipKind::PendingMigration) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::PendingMigrationCannotConvert);
    }
    return {};
}

ll::Expected<> LandPolicy::validateToLeased(
    LandRegistry&                registry,
    mce::UUID const&             uuid,
    std::shared_ptr<Land> const& land,
    int                          days
) {
    if (!land) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandNotFound);
    }
    if (!registry.isOperator(uuid)) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::AdminOnly);
    }
    if (!ConfigProvider::isLeasingEnabled()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasingDisabled);
    }
    // 转租赁要求领地为玩家持有，必须是有效的租赁人
    switch (land->getOwnershipKind()) {
    case LandOwnershipKind::Player:
        break;
    case LandOwnershipKind::PendingMigration:
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::PendingMigrationCannotConvert);
    case LandOwnershipKind::Ownerless:
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::OwnerlessCannotToLeased);
    case LandOwnershipKind::System:
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::SystemOwnedCannotToLeased);
    }
    if (land->isLeased()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::AlreadyLeasedLand);
    }
    if (!land->isOrdinaryLand()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::NonOrdinaryCannotToLeased);
    }
    if (auto res = validateLeasingMode(land); !res) {
        return res;
    }
    return validateLeaseDuration(days);
}

ll::Expected<> LandPolicy::validateCleanExpiredDays(int daysOverdue) {
    if (daysOverdue < 0) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::InvalidCleanExpiredDays);
    }
    return {};
}

ll::Expected<> LandPolicy::validateBoughtLand(std::shared_ptr<Land> const& land) {
    if (!land) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandNotFound);
    }
    if (!land->isBought()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasedLandUnsupported);
    }
    return {};
}

ll::Expected<>
LandPolicy::validateSubLandRelation(std::shared_ptr<Land> const& parent, std::shared_ptr<Land> const& sub) {
    if (!parent || !sub) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LandNotFound);
    }
    if (!parent->isBought() || !sub->isBought()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::LeasedLandUnsupported);
    }
    if (!sub->isOrdinaryLand()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::SubLandMustBeOrdinary);
    }
    if (!sub->is3D()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::SubLandMustBe3D);
    }
    if (parent->getDimensionId() != sub->getDimensionId()) {
        return ll::makeError<LandPolicyError>(LandPolicyErrorCode::SubLandDimensionMismatch);
    }
    return {};
}

} // namespace land
