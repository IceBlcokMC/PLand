#include "pland/land/validator/LandCreateError.h"

#include "pland/Global.h"

#include <any>
#include <string>
#include <string_view>

namespace land {

LandCreateErrorCategory const& LandCreateErrorCategory::getInstance() noexcept {
    static LandCreateErrorCategory instance;
    return instance;
}

std::string_view LandCreateErrorCategory::name() const noexcept { return kCategoryName; }

std::string LandCreateErrorCategory::message(int value, std::any const& ctx, std::string_view locale) const noexcept {
    try {
        switch (static_cast<LandCreateErrorCode>(value)) {
        case LandCreateErrorCode::None:
            return "无错误"_trl(locale);
        case LandCreateErrorCode::DimensionUnavailable:
            return "无法获取维度"_trl(locale);
        case LandCreateErrorCode::LandInForbiddenRange:
            if (auto const* p = std::any_cast<LandCreateErrorContext::RangePair>(&ctx)) {
                return "领地范围在禁止区域内，当前范围: {0}, 禁止区域: {1}"_trl(
                    locale,
                    p->current.toString(),
                    p->other.toString()
                );
            }
            break;
        case LandCreateErrorCode::LandInLeaseOnlyRange:
            if (auto const* p = std::any_cast<LandCreateErrorContext::RangePair>(&ctx)) {
                return "领地范围在仅租赁区域内，当前范围: {0}, 租赁区域: {1}"_trl(
                    locale,
                    p->current.toString(),
                    p->other.toString()
                );
            }
            break;
        case LandCreateErrorCode::LandRangeTooSmall:
            if (auto const* p = std::any_cast<LandCreateErrorContext::RangeLimit>(&ctx)) {
                return "领地范围过小，最小范围: {0}"_trl(locale, p->limit);
            }
            break;
        case LandCreateErrorCode::LandRangeTooLarge:
            if (auto const* p = std::any_cast<LandCreateErrorContext::RangeLimit>(&ctx)) {
                return "领地范围过大，最大范围: {0}"_trl(locale, p->limit);
            }
            break;
        case LandCreateErrorCode::LandHeightOutOfDimensionRange:
            if (auto const* p = std::any_cast<LandCreateErrorContext::HeightPair>(&ctx)) {
                return "领地过高(维度高度)，当前高度: {0}, 最大高度: {1}(min/max)"_trl(locale, p->actual, p->limit);
            }
            break;
        case LandCreateErrorCode::LandHeightTooSmall:
            if (auto const* p = std::any_cast<LandCreateErrorContext::HeightPair>(&ctx)) {
                return "领地高度过低 {0}<{1}"_trl(locale, p->actual, p->limit);
            }
            break;
        case LandCreateErrorCode::LandRangeConflict:
            if (auto const* p = std::any_cast<LandCreateErrorContext::LandRef>(&ctx)) {
                return "当前领地范围与领地 {0}({1}) 重叠，请调整领地范围!"_trl(locale, p->name, p->id);
            }
            break;
        case LandCreateErrorCode::LandSpacingTooSmall:
            if (auto const* p = std::any_cast<LandCreateErrorContext::LandSpacing>(&ctx)) {
                return "当前领地范围与领地 {0}({1}) 间距过小，请调整领地范围\n当前间距: {2}, 最小间距: {3}"_trl(
                    locale,
                    p->land.name,
                    p->land.id,
                    p->spacing,
                    p->minSpacing
                );
            }
            break;
        case LandCreateErrorCode::SubLandNotInParent:
            if (auto const* p = std::any_cast<LandCreateErrorContext::RangePair>(&ctx)) {
                return "子领地范围不在父领地范围内，当前范围: {0}, 父领地范围: {1}"_trl(
                    locale,
                    p->current.toString(),
                    p->other.toString()
                );
            }
            break;
        }

        return "未知错误: {}"_trl(locale, value);
    } catch (...) {
        return "未知错误";
    }
}

} // namespace land

namespace land::infra {

IErrorCategory const& ErrorCodeTraits<LandCreateErrorCode>::category() noexcept {
    return LandCreateErrorCategory::getInstance();
}

} // namespace land::infra
