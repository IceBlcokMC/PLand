#pragma once
#include "pland/Global.h"
#include "pland/infra/error/ErrorCode.h"
#include "pland/infra/error/IErrorCategory.h"

#include <any>
#include <cstdint>
#include <string>
#include <string_view>

namespace land::service {

/// LandService 业务流程失败原因
enum class LandServiceErrorCode : uint8_t {
    None                      = 0,
    LandNotFound              = 1,
    InsufficientBalance       = 2,
    EconomyRefundFailed       = 3,
    EconomyRefundRevertFailed = 4,
    EconomyDiffRefundFailed   = 5,
    PriceExpressionInvalid    = 6,
    RequestCancelled          = 7,
    LandResizeFailed          = 8,
    MemberAddFailed           = 9,
    MemberRemoveFailed        = 10,
    TeleportPosSetFailed      = 11,
    ServiceAlreadyInitialized = 12,
};

class LandServiceErrorCategory final : public infra::IErrorCategory {
public:
    inline static constexpr std::string_view kCategoryName = "Service";

    LDNDAPI static LandServiceErrorCategory const& getInstance() noexcept;

    [[nodiscard]] LDAPI std::string_view name() const noexcept override;

    [[nodiscard]] LDAPI std::string
                        message(int value, std::any const& ctx, std::string_view locale) const noexcept override;
};

} // namespace land::service

namespace land::infra {

template <>
struct ErrorCodeTraits<service::LandServiceErrorCode> {
    [[nodiscard]] inline static IErrorCategory const& category() noexcept {
        return service::LandServiceErrorCategory::getInstance();
    }
};

} // namespace land::infra
