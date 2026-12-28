#pragma once
#include "pland/infra/error/IErrorCategory.h"

#include <type_traits>

namespace land::infra {

/// 错误码枚举约束：底层类型大小不能超过 int
template <class Enum>
concept ErrorCodeEnum = std::is_enum_v<Enum> && sizeof(Enum) <= sizeof(int);

/// 各模块错误码枚举的显式特化入口，用于关联错误码与 category
template <class Enum>
struct ErrorCodeTraits;

/**
 * @brief 类型擦除的错误码
 *
 * 保存模块 category 与模块内错误码值，不依赖具体模块的错误码枚举类型。
 */
class ErrorCode {
public:
    template <ErrorCodeEnum Enum>
    inline ErrorCode(Enum code) noexcept
    : mCategory(&ErrorCodeTraits<Enum>::category()),
      mValue(static_cast<int>(code)) {
        static_assert(
            sizeof(std::underlying_type_t<Enum>) <= sizeof(int),
            "ErrorCode enum underlying type must not be larger than int"
        );
    }

    [[nodiscard]] inline IErrorCategory const& category() const noexcept { return *mCategory; }

    [[nodiscard]] inline int value() const noexcept { return mValue; }

    [[nodiscard]] inline bool operator==(ErrorCode const& other) const noexcept {
        return mCategory == other.mCategory && mValue == other.mValue;
    }

    template <ErrorCodeEnum Enum>
    [[nodiscard]] inline bool is(Enum code) const noexcept {
        return *this == ErrorCode{code};
    }

private:
    IErrorCategory const* mCategory;
    int                   mValue;
};

} // namespace land::infra
