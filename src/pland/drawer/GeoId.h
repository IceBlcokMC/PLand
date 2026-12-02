#pragma once
#include <cstdint>

namespace land::drawer {

struct GeoId {
    uint64_t value{0};

    inline static constexpr uint64_t kInvalid = 0;

    constexpr      operator bool() const { return value != kInvalid; }
    constexpr bool operator==(GeoId const& other) const { return value == other.value; }

    GeoId() = default;
    constexpr explicit GeoId(uint64_t v) : value(v) {}
};

inline constexpr GeoId kInvalidGeoId{GeoId::kInvalid};

} // namespace land::drawer