#include "pland/land/policy/LandPolicyError.h"

#include "pland/Global.h"

#include <any>
#include <string>
#include <string_view>

namespace land {

LandPolicyErrorCategory const& LandPolicyErrorCategory::getInstance() noexcept {
    static LandPolicyErrorCategory instance;
    return instance;
}

std::string_view LandPolicyErrorCategory::name() const noexcept { return kCategoryName; }

std::string LandPolicyErrorCategory::message(int value, std::any const& ctx, std::string_view locale) const noexcept {
    try {
        switch (static_cast<LandPolicyErrorCode>(value)) {
        case LandPolicyErrorCode::None:
            return "无错误"_trl(locale);
        case LandPolicyErrorCode::LandNotFound:
            return "操作失败，领地不存在"_trl(locale);
        case LandPolicyErrorCode::OwnerlessRequiresAdmin:
            return "无主领地仅允许领地管理员管理"_trl(locale);
        case LandPolicyErrorCode::NotOwner:
            return "操作失败，您不是领地主人"_trl(locale);
        case LandPolicyErrorCode::LandStateNotOperable:
            return "当前领地状态不允许此操作"_trl(locale);
        case LandPolicyErrorCode::DimensionNotAllowedForPurchase:
            return "你所在的维度无法购买领地"_trl(locale);
        case LandPolicyErrorCode::LandTypeNotEnabled:
            return "当前领地类型未启用，请联系管理员"_trl(locale);
        case LandPolicyErrorCode::SubLandDisabled:
            return "子领地功能未启用"_trl(locale);
        case LandPolicyErrorCode::LeasedLandCannotCreateSub:
            return "租赁领地暂不支持创建子领地"_trl(locale);
        case LandPolicyErrorCode::OwnerlessSubRequiresAdmin:
            return "无主领地仅允许管理员创建子领地"_trl(locale);
        case LandPolicyErrorCode::CannotCreateMoreSubLand:
            return "操作失败，当前领地无法继续创建子领地"_trl(locale);
        case LandPolicyErrorCode::CannotResizeLand:
            return "操作失败，当前领地无法调整大小"_trl(locale);
        case LandPolicyErrorCode::LeasedLandCannotResize:
            return "租赁领地暂不支持调整范围"_trl(locale);
        case LandPolicyErrorCode::LeasedLandUnsupported:
            return "租赁领地不支持此操作"_trl(locale);
        case LandPolicyErrorCode::InvalidRemovalPolicy:
            return "该领地无法删除, 指定的删除策略不合法"_trl(locale);
        case LandPolicyErrorCode::DescendantContainsOwnerless:
            return "下属包含无主领地，请联系领地管理员操作"_trl(locale);
        case LandPolicyErrorCode::OwnerlessFeatureDisabled:
            return "无主领地功能未启用"_trl(locale);
        case LandPolicyErrorCode::AdminOnly:
            return "仅领地管理员可以执行此操作"_trl(locale);
        case LandPolicyErrorCode::AlreadyOwnerless:
            return "该领地已经是无主领地"_trl(locale);
        case LandPolicyErrorCode::LeasedCannotSetOwnerless:
            return "租赁领地需先买断后才能转为无主领地"_trl(locale);
        case LandPolicyErrorCode::NonOrdinaryCannotSetOwnerless:
            return "非普通领地不能转为无主领地"_trl(locale);
        case LandPolicyErrorCode::InvalidTargetOwner:
            return "请选择有效的玩家作为领地主"_trl(locale);
        case LandPolicyErrorCode::CannotTransferToSelf:
            return "不能将领地转让给自己, 左手倒右手哦!"_trl(locale);
        case LandPolicyErrorCode::OwnerlessCannotAddMember:
            return "无主领地不能添加成员，请先设置领地主"_trl(locale);
        case LandPolicyErrorCode::InvalidTargetMember:
            return "请选择有效的玩家作为成员"_trl(locale);
        case LandPolicyErrorCode::OwnerCannotBeMember:
            return "操作失败，领地主人不能被添加为成员"_trl(locale);
        case LandPolicyErrorCode::AlreadyMember:
            return "操作失败，该玩家已经是领地成员"_trl(locale);
        case LandPolicyErrorCode::NotMember:
            return "操作失败，该玩家不是领地成员"_trl(locale);
        case LandPolicyErrorCode::TeleportOutOfRange:
            return "设置传送点失败，传送点不在领地范围内"_trl(locale);
        case LandPolicyErrorCode::LeasedLandCannotRefund:
            return "租赁领地不支持退款"_trl(locale);
        case LandPolicyErrorCode::PendingMigrationCannotRefund:
            return "领地主人数据待迁移，无法退款，请等主人上线后再操作"_trl(locale);
        case LandPolicyErrorCode::SystemOwnedCannotRefund:
            return "系统领地没有有效的主人接受退款，无法执行退款"_trl(locale);
        case LandPolicyErrorCode::OwnerlessCannotRefund:
            return "无主领地没有有效的主人接受退款，无法执行退款"_trl(locale);
        case LandPolicyErrorCode::NotLeasedLand:
            return "当前领地不是租赁模式"_trl(locale);
        case LandPolicyErrorCode::LeasedLandInvalidHierarchy:
            return "租赁领地存在非法的层级关系"_trl(locale);
        case LandPolicyErrorCode::InvalidLeaseState:
            return "租赁领地状态异常"_trl(locale);
        case LandPolicyErrorCode::InvalidLeaseDuration:
            return "租赁天数不合法"_trl(locale);
        case LandPolicyErrorCode::InvalidRenewDuration:
            return "续租天数不合法"_trl(locale);
        case LandPolicyErrorCode::LeasingDisabled:
            return "租赁模式未启用"_trl(locale);
        case LandPolicyErrorCode::DimensionNotAllowedForLeasing:
            return "你所在的维度无法租赁领地"_trl(locale);
        case LandPolicyErrorCode::LeaseExpiredCannotRenew:
            return "领地已过期，无法续租"_trl(locale);
        case LandPolicyErrorCode::LeaseNotActiveCannotFreeze:
            return "只有正常状态的租赁领地才能被冻结"_trl(locale);
        case LandPolicyErrorCode::InvalidTimestamp:
            return "无效的时间戳"_trl(locale);
        case LandPolicyErrorCode::LeaseStartNotBeforeEnd:
            return "租赁开始时间必须早于结束时间"_trl(locale);
        case LandPolicyErrorCode::LeaseEndNotAfterStart:
            return "租赁结束时间必须晚于开始时间"_trl(locale);
        case LandPolicyErrorCode::PendingMigrationCannotConvert:
            return "待迁移领地不能转换"_trl(locale);
        case LandPolicyErrorCode::OwnerlessCannotToLeased:
            return "无主领地不能转为租赁领地，请先设置领地主"_trl(locale);
        case LandPolicyErrorCode::SystemOwnedCannotToLeased:
            return "系统领地不能转为租赁领地"_trl(locale);
        case LandPolicyErrorCode::AlreadyLeasedLand:
            return "该领地已经是租赁领地"_trl(locale);
        case LandPolicyErrorCode::NonOrdinaryCannotToLeased:
            return "只有普通领地可以转为租赁领地"_trl(locale);
        case LandPolicyErrorCode::InvalidCleanExpiredDays:
            return "过期天数必须为非负整数"_trl(locale);
        case LandPolicyErrorCode::SubLandMustBeOrdinary:
            return "子领地必须是普通领地"_trl(locale);
        case LandPolicyErrorCode::SubLandMustBe3D:
            return "子领地必须是3D领地"_trl(locale);
        case LandPolicyErrorCode::SubLandDimensionMismatch:
            return "子领地必须与父领地位于同一维度"_trl(locale);
        case LandPolicyErrorCode::PlayerLandCountExceeded:
            if (auto const* p = std::any_cast<LandPolicyErrorContext::PlayerLandCount>(&ctx)) {
                return "领地数量超过上限, 当前领地数量: {0}, 最大领地数量: {1}"_trl(locale, p->current, p->max);
            }
            break;
        case LandPolicyErrorCode::InvalidLandOwner:
            return "领地归属者无效"_trl(locale);
        }

        return "未知错误: {}"_trl(locale, value);
    } catch (...) {
        return "未知错误";
    }
}

} // namespace land

namespace land::infra {

IErrorCategory const& ErrorCodeTraits<LandPolicyErrorCode>::category() noexcept {
    return LandPolicyErrorCategory::getInstance();
}

} // namespace land::infra
