#pragma once
#include "pland/infra/error/Error.h"

#include <any>

namespace land {

using LandError = infra::Error;

template <class Enum>
[[nodiscard]] inline ll::Unexpected makeLandError(Enum code, std::any ctx = {}) {
    return infra::makeError(code, std::move(ctx));
}

} // namespace land
