#pragma once
#include "pland/Global.h"
#include "pland/infra/error/ErrorCode.h"

#include "ll/api/Expected.h"

#include <any>
#include <string>
#include <string_view>

namespace land::infra {

/**
 * @brief 通用错误对象
 *
 * 持有类型擦除后的错误码与上下文，消息由对应 category 延迟生成。
 */
class Error final : public ll::ErrorInfoBase {
public:
    LDAPI Error(ErrorCode code, std::any ctx = {});

    [[nodiscard]] inline ErrorCode const& code() const noexcept { return mCode; }

    [[nodiscard]] inline std::any const& ctx() const noexcept { return mCtx; }

    LDAPI std::string message(std::string_view locale) const noexcept override;

private:
    ErrorCode mCode;
    std::any  mCtx;
};

template <class Enum>
[[nodiscard]] inline ll::Unexpected makeError(Enum code, std::any ctx = {}) {
    return ll::makeError<Error>(ErrorCode{code}, std::move(ctx));
}

} // namespace land::infra
