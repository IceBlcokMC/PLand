#pragma once
#include "pland/Global.h"
#include "pland/aabb/LandAABB.h"

#include "ll/api/Expected.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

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

class LandCreateError final : public ll::ErrorInfoBase {
public:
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

    using Payload = std::variant<std::monostate, RangeLimit, HeightPair, RangePair, LandRef, LandSpacing>;

    explicit LandCreateError(LandCreateErrorCode code, Payload payload = {})
    : mCode(code),
      mPayload(std::move(payload)) {}

    [[nodiscard]] LandCreateErrorCode code() const noexcept { return mCode; }

    [[nodiscard]] Payload const& payload() const noexcept { return mPayload; }

    LDAPI std::string message(std::string_view locale) const noexcept override;

private:
    LandCreateErrorCode mCode;
    Payload             mPayload;
};

} // namespace land
