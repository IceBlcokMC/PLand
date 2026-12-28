#pragma once
#include "pland/Global.h"
#include "pland/infra/error/ErrorCode.h"
#include "pland/infra/error/IErrorCategory.h"

#include <any>
#include <cstdint>
#include <string>
#include <string_view>

namespace land {

/// LandPolicy 检查失败原因
enum class LandPolicyErrorCode : uint8_t {
    None                           = 0,
    LandNotFound                   = 1,
    OwnerlessRequiresAdmin         = 2,
    NotOwner                       = 3,
    LandStateNotOperable           = 4,
    DimensionNotAllowedForPurchase = 5,
    LandTypeNotEnabled             = 6,
    SubLandDisabled                = 7,
    LeasedLandCannotCreateSub      = 8,
    OwnerlessSubRequiresAdmin      = 9,
    CannotCreateMoreSubLand        = 10,
    CannotResizeLand               = 11,
    LeasedLandCannotResize         = 12,
    LeasedLandUnsupported          = 13,
    InvalidRemovalPolicy           = 14,
    DescendantContainsOwnerless    = 15,
    OwnerlessFeatureDisabled       = 16,
    AdminOnly                      = 17,
    AlreadyOwnerless               = 18,
    LeasedCannotSetOwnerless       = 19,
    NonOrdinaryCannotSetOwnerless  = 20,
    InvalidTargetOwner             = 21,
    CannotTransferToSelf           = 22,
    OwnerlessCannotAddMember       = 23,
    InvalidTargetMember            = 24,
    OwnerCannotBeMember            = 25,
    AlreadyMember                  = 26,
    NotMember                      = 27,
    TeleportOutOfRange             = 28,
    LeasedLandCannotRefund         = 29,
    PendingMigrationCannotRefund   = 30,
    SystemOwnedCannotRefund        = 31,
    OwnerlessCannotRefund          = 32,
    NotLeasedLand                  = 33,
    LeasedLandInvalidHierarchy     = 34,
    InvalidLeaseState              = 35,
    InvalidLeaseDuration           = 36,
    InvalidRenewDuration           = 37,
    LeasingDisabled                = 38,
    DimensionNotAllowedForLeasing  = 39,
    LeaseExpiredCannotRenew        = 40,
    LeaseNotActiveCannotFreeze     = 41,
    InvalidTimestamp               = 42,
    LeaseStartNotBeforeEnd         = 43,
    LeaseEndNotAfterStart          = 44,
    PendingMigrationCannotConvert  = 45,
    OwnerlessCannotToLeased        = 46,
    SystemOwnedCannotToLeased      = 47,
    AlreadyLeasedLand              = 48,
    NonOrdinaryCannotToLeased      = 49,
    InvalidCleanExpiredDays        = 50,
    SubLandMustBeOrdinary          = 51,
    SubLandMustBe3D                = 52,
    SubLandDimensionMismatch       = 53,
    PlayerLandCountExceeded        = 54,
    InvalidLandOwner               = 55,
    InvalidParentLandOwner         = 56,
};

namespace LandPolicyErrorContext {

struct PlayerLandCount {
    int current;
    int max;
};

} // namespace LandPolicyErrorContext

class LandPolicyErrorCategory final : public infra::IErrorCategory {
public:
    inline static constexpr std::string_view kCategoryName = "Policy";

    LDNDAPI static LandPolicyErrorCategory const& getInstance() noexcept;

    [[nodiscard]] LDAPI std::string_view name() const noexcept override;

    [[nodiscard]] LDAPI std::string
                        message(int value, std::any const& ctx, std::string_view locale) const noexcept override;
};

} // namespace land

namespace land::infra {

template <>
struct ErrorCodeTraits<LandPolicyErrorCode> {
    [[nodiscard]] inline static IErrorCategory const& category() noexcept {
        return LandPolicyErrorCategory::getInstance();
    }
};

} // namespace land::infra
