#pragma once
#include <compare>
#include <cstdint>

namespace land {

struct SelectorId final {
    using type = uint64_t;

    inline static constexpr type kInvalid = 0;

    type v{kInvalid};

    constexpr SelectorId() = default;
    constexpr explicit SelectorId(type v) noexcept : v(v) {}

    constexpr explicit operator bool() const { return v != kInvalid; }

    constexpr auto operator<=>(SelectorId const&) const noexcept = default;
};

inline constexpr SelectorId kInvalidSelectorId{};

} // namespace land

namespace std {
template <>
struct hash<land::SelectorId> {
    [[nodiscard]] inline constexpr size_t operator()(land::SelectorId const& id) const noexcept { return id.v; }
};
} // namespace std