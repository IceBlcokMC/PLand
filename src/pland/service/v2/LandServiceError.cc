#include "pland/service/v2/LandServiceError.h"

#include "pland/Global.h"

#include <any>
#include <string>
#include <string_view>

namespace land::service {

LandServiceErrorCategory const& LandServiceErrorCategory::getInstance() noexcept {
    static LandServiceErrorCategory instance;
    return instance;
}

std::string_view LandServiceErrorCategory::name() const noexcept { return kCategoryName; }

std::string LandServiceErrorCategory::message(int value, std::any const&, std::string_view locale) const noexcept {
    try {
        switch (static_cast<LandServiceErrorCode>(value)) {
        case LandServiceErrorCode::None:
            return "无错误"_trl(locale);
        case LandServiceErrorCode::LandNotFound:
            return "操作失败，领地不存在"_trl(locale);
        case LandServiceErrorCode::InsufficientBalance:
            return "您的余额不足，无法购买"_trl(locale);
        case LandServiceErrorCode::EconomyRefundFailed:
            return "经济系统异常, 处理退款失败"_trl(locale);
        case LandServiceErrorCode::EconomyRefundRevertFailed:
            return "经济系统异常, 撤销退款失败"_trl(locale);
        case LandServiceErrorCode::EconomyDiffRefundFailed:
            return "经济系统异常,退还差价失败"_trl(locale);
        case LandServiceErrorCode::PriceExpressionInvalid:
            return "价格表达式解析失败，请联系管理员"_trl(locale);
        case LandServiceErrorCode::RequestCancelled:
            return "操作失败，请求被取消"_trl(locale);
        case LandServiceErrorCode::LandResizeFailed:
            return "操作失败，当前领地无法调整大小"_trl(locale);
        case LandServiceErrorCode::MemberAddFailed:
            return "操作失败，添加领地成员失败"_trl(locale);
        case LandServiceErrorCode::MemberRemoveFailed:
            return "操作失败，移除领地成员失败"_trl(locale);
        case LandServiceErrorCode::TeleportPosSetFailed:
            return "设置传送点失败"_trl(locale);
        case LandServiceErrorCode::ServiceAlreadyInitialized:
            return "领地服务已初始化"_trl(locale);
        }

        return "未知错误: {}"_trl(locale, value);
    } catch (...) {
        return "未知错误";
    }
}

} // namespace land::service

namespace land::infra {

IErrorCategory const& ErrorCodeTraits<service::LandServiceErrorCode>::category() noexcept {
    return service::LandServiceErrorCategory::getInstance();
}

} // namespace land::infra
