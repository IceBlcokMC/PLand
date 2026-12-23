#pragma once
#include "pland/Global.h"
#include "pland/land/LandRefundSettlement.h"

#include "ll/api/Expected.h"

#include <ctime>
#include <memory>
#include <string_view>

class Player;
class Vec3;

namespace mce {
class UUID;
}

namespace land {

class Land;
class LandAABB;
class LandRegistry;
enum class LandRemovalPolicy : uint8_t;
enum class LandRole : uint8_t;

namespace service {
class LandHierarchyService;
class LandPriceService;
} // namespace service

/**
 * 领地操作策略。
 *
 * 无状态：所有检查所需的运行时数据均由调用方传入，检查结果统一以 ll::Expected 返回。
 * 仅负责判断“能不能做”，不产生任何数据修改、事件或经济副作用。
 */
class LandPolicy {
public:
    LandPolicy() = delete;

    /// 检查操作者是否可管理该领地（领地主或管理员，无主领地仅管理员）
    LDNDAPI static ll::Expected<> validateManage(
        LandRegistry&                registry,
        mce::UUID const&             uuid,
        std::shared_ptr<Land> const& land,
        std::string_view             locale
    );

    /// 解析操作者在领地中的有效角色（管理员优先；无主或冻结租赁领地降级为 Actor）
    LDNDAPI static ll::Expected<LandRole>
    resolveRole(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land);

    /// 检查操作者能否操作领地设置（管理权限；非管理员在租赁冻结/过期状态下禁止操作）
    LDNDAPI static ll::Expected<>
    validateOperable(Player& player, std::shared_ptr<Land> const& land, LandRegistry& registry);

    /// 普通领地创建前置检查：维度、购买模式、玩家领地数量上限
    LDNDAPI static ll::Expected<> validateCreateOrdinary(Player& player, bool is3D, LandRegistry& registry);

    /// 普通领地创建完整检查：前置检查 + 范围合法性、禁止区、冲突、仅租赁区
    LDNDAPI static ll::Expected<>
    validateCreateOrdinary(Player& player, std::shared_ptr<Land> const& land, LandRegistry& registry);

    /// 子领地创建前置检查：管理权限、功能开关、父领地维度与购买模式、父领地非租赁、无主父领地仅管理员可创建、嵌套与数量限制
    LDNDAPI static ll::Expected<>
    validateCreateSub(Player& player, std::shared_ptr<Land> const& parent, LandRegistry& registry);

    /// 子领地创建完整检查：前置检查 + 范围合法性、父领地范围内与间距
    LDNDAPI static ll::Expected<> validateCreateSub(
        Player&                        player,
        std::shared_ptr<Land> const&   parent,
        LandAABB const&                range,
        LandRegistry&                  registry,
        service::LandHierarchyService& hierarchy
    );

    /// 范围调整前置检查：管理权限、普通领地、非租赁
    LDNDAPI static ll::Expected<>
    validateResize(Player& player, std::shared_ptr<Land> const& land, LandRegistry& registry);

    /// 范围调整完整检查：前置检查 + 新范围合法性、禁止区、冲突、仅租赁区
    LDNDAPI static ll::Expected<>
    validateResize(Player& player, std::shared_ptr<Land> const& land, LandAABB const& newRange, LandRegistry& registry);

    /// 删除检查：操作权限与租赁状态、删除策略与领地类型匹配、层级删除要求买断制、下属无主领地限制、退款资格（租赁领地不退款）
    LDNDAPI static ll::Expected<LandRefundSettlement> validateDelete(
        Player&                        player,
        std::shared_ptr<Land> const&   land,
        LandRemovalPolicy              policy,
        LandRegistry&                  registry,
        service::LandHierarchyService& hierarchy,
        service::LandPriceService&     price
    );

    /// 转为无主检查：管理权限、功能开关、管理员限制、仅普通领地、非无主非租赁、待迁移归属拒绝、退款资格
    LDNDAPI static ll::Expected<LandRefundSettlement> validateSetOwnerless(
        Player&                      player,
        std::shared_ptr<Land> const& land,
        LandRegistry&                registry,
        service::LandPriceService&   price
    );

    /// 转让检查：操作权限与租赁状态、系统归属仅管理员可转让、目标有效性、不能转让给自己（管理员除外）、目标领地数量上限
    LDNDAPI static ll::Expected<> validateTransfer(
        Player&                      player,
        std::shared_ptr<Land> const& land,
        mce::UUID const&             target,
        LandRegistry&                registry
    );

    /// 添加成员检查：操作权限与租赁状态、领地须为玩家持有、目标有效且非主人非成员
    LDNDAPI static ll::Expected<> validateAddMember(
        Player&                      player,
        std::shared_ptr<Land> const& land,
        mce::UUID const&             target,
        LandRegistry&                registry
    );

    /// 移除成员检查：操作权限与租赁状态、目标是否为成员
    LDNDAPI static ll::Expected<> validateRemoveMember(
        Player&                      player,
        std::shared_ptr<Land> const& land,
        mce::UUID const&             target,
        LandRegistry&                registry
    );

    /// 修改名称检查：操作权限与租赁状态、名称长度与换行规则
    LDNDAPI static ll::Expected<>
    validateSetName(Player& player, std::shared_ptr<Land> const& land, std::string_view name, LandRegistry& registry);

    /// 修改权限表检查：操作权限与租赁状态
    LDNDAPI static ll::Expected<>
    validateSetPermTable(Player& player, std::shared_ptr<Land> const& land, LandRegistry& registry);

    /// 设置传送点检查：操作权限与租赁状态、坐标位于领地范围内
    LDNDAPI static ll::Expected<> validateSetTeleportPos(
        Player&                      player,
        std::shared_ptr<Land> const& land,
        Vec3 const&                  point,
        LandRegistry&                registry
    );

    /// 退款检查：租赁状态、归属类型、主人在线状态，返回结算信息（无需退款时金额为 0）
    LDNDAPI static ll::Expected<LandRefundSettlement> validateRefund(
        std::shared_ptr<Land> const& land,
        bool                         recursive,
        service::LandPriceService&   price,
        std::string_view             locale
    );

    /// 租赁领地状态检查：领地存在、租赁模式、无父子层级、租赁状态有效
    LDNDAPI static ll::Expected<> validateLeasedLand(std::shared_ptr<Land> const& land, std::string_view locale);

    /// 租赁租期检查：租期在配置的最小/最大天数范围内
    LDNDAPI static ll::Expected<> validateLeaseDuration(int days, std::string_view locale);

    /// 续租租期检查：续租天数在配置的最小/最大天数范围内
    LDNDAPI static ll::Expected<> validateRenewDuration(int days, std::string_view locale);

    /// 租赁创建检查：租赁功能、维度、2D/3D 模式、租期、数量、范围与冲突
    LDNDAPI static ll::Expected<>
    validateCreateLeasedLand(Player& player, std::shared_ptr<Land> const& land, int days, LandRegistry& registry);

    /// 续租检查：租赁领地状态、未过期、续租天数、领地主或管理员权限
    LDNDAPI static ll::Expected<>
    validateRenewLease(Player& player, std::shared_ptr<Land> const& land, int days, LandRegistry& registry);

    /// 强制冻结检查：租赁领地且处于正常期
    LDNDAPI static ll::Expected<> validateFreezeLease(std::shared_ptr<Land> const& land, std::string_view locale);

    /// 强制回收检查：租赁领地
    LDNDAPI static ll::Expected<> validateRecycleLease(std::shared_ptr<Land> const& land, std::string_view locale);

    /// 设置租赁开始时间检查：租赁领地、时间戳合法、早于当前结束时间
    LDNDAPI static ll::Expected<>
    validateLeaseStartAt(std::shared_ptr<Land> const& land, time_t startAt, std::string_view locale);

    /// 设置租赁结束时间检查：租赁领地、时间戳合法、晚于当前开始时间
    LDNDAPI static ll::Expected<>
    validateLeaseEndAt(std::shared_ptr<Land> const& land, time_t endAt, std::string_view locale);

    /// 租赁转买断检查：仅管理员、租赁领地状态有效、非待迁移归属（系统归属可转换）
    LDNDAPI static ll::Expected<> validateToBought(
        LandRegistry&                registry,
        mce::UUID const&             uuid,
        std::shared_ptr<Land> const& land,
        std::string_view             locale
    );

    /// 买断转租赁检查：仅管理员、租赁配置与租期合法、非待迁移、仅玩家归属、普通非租赁领地
    LDNDAPI static ll::Expected<> validateToLeased(
        LandRegistry&                registry,
        mce::UUID const&             uuid,
        std::shared_ptr<Land> const& land,
        int                          days,
        std::string_view             locale
    );

    /// 清理过期领地参数检查：过期天数必须为非负整数
    LDNDAPI static ll::Expected<> validateCleanExpiredDays(int daysOverdue, std::string_view locale);

    /// 父子层级基础检查：领地存在且为买断制领地（租赁领地不得参与层级）
    LDNDAPI static ll::Expected<> validateBoughtLand(std::shared_ptr<Land> const& land, std::string_view locale);

    /// 子领地关系检查：双方为买断制领地、子领地为 3D 普通领地、与父领地同维度并满足位置规则
    LDNDAPI static ll::Expected<> validateSubLandRelation(
        std::shared_ptr<Land> const&   parent,
        std::shared_ptr<Land> const&   sub,
        service::LandHierarchyService& hierarchy,
        std::string_view               locale
    );
};

} // namespace land
