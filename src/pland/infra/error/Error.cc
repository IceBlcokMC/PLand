#include "pland/infra/error/Error.h"

namespace land::infra {

Error::Error(ErrorCode code, std::any ctx) : mCode(code), mCtx(std::move(ctx)) {}

std::string Error::message(std::string_view locale) const noexcept {
    try {
        return mCode.category().message(mCode.value(), mCtx, locale);
    } catch (...) {
        return "未知错误";
    }
}

} // namespace land::infra
