#pragma once
#include "pland/Global.h"
#include "pland/aabb/LandAABB.h"
#include "pland/infra/error/ErrorCode.h"
#include "pland/infra/error/IErrorCategory.h"

#include <any>
#include <cstdint>
#include <string>
#include <string_view>

namespace land {

/// 领地创建校验失败原因
enum class LandCreateErrorCode : uint8_t {
    None                          = 0,
    DimensionUnavailable          = 1,
    LandInForbiddenRange          = 2,
    LandInLeaseOnlyRange          = 3,
    LandRangeTooSmall             = 4,
    LandRangeTooLarge             = 5,
    LandHeightOutOfDimensionRange = 6,
    LandHeightTooSmall            = 7,
    LandRangeConflict             = 8,
    LandSpacingTooSmall           = 9,
    SubLandNotInParent            = 10,
};

namespace LandCreateErrorContext {

struct RangeLimit {
    int limit;
};

struct HeightPair {
    int actual;
    int limit;
};

struct RangePair {
    LandAABB current;
    LandAABB other;
};

struct LandRef {
    std::string name;
    LandID      id;
};

struct LandSpacing {
    LandRef land;
    int     spacing;
    int     minSpacing;
};

} // namespace LandCreateErrorContext

class LandCreateErrorCategory final : public infra::IErrorCategory {
public:
    inline static constexpr std::string_view kCategoryName = "Validator";

    LDNDAPI static LandCreateErrorCategory const& getInstance() noexcept;

    [[nodiscard]] LDAPI std::string_view name() const noexcept override;

    [[nodiscard]] LDAPI std::string
                        message(int value, std::any const& ctx, std::string_view locale) const noexcept override;
};

} // namespace land

namespace land::infra {

template <>
struct ErrorCodeTraits<LandCreateErrorCode> {
    [[nodiscard]] inline static IErrorCategory const& category() noexcept {
        return LandCreateErrorCategory::getInstance();
    }
};

} // namespace land::infra
