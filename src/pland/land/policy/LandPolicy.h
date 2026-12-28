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

    /// 校验操作者的领地管理权限
    LDNDAPI static ll::Expected<>
    validateManage(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land);

    /// 解析操作者在领地中的有效角色
    LDNDAPI static ll::Expected<LandRole>
    resolveRole(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land);

    /// 校验操作者是否可以修改领地设置
    LDNDAPI static ll::Expected<>
    validateOperable(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land);

    /// 校验玩家领地数量未超限
    LDNDAPI static ll::Expected<> validatePlayerLandCount(LandRegistry& registry, mce::UUID const& uuid);

    /// 校验普通领地创建的前置条件
    LDNDAPI static ll::Expected<> validateCreateOrdinary(LandRegistry& registry, Player& player, bool is3D);

    /// 校验普通领地创建条件，包含范围校验
    LDNDAPI static ll::Expected<>
    validateCreateOrdinary(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land);

    /// 校验子领地创建的前置条件
    LDNDAPI static ll::Expected<>
    validateCreateSub(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& parent);

    /// 校验子领地创建条件，包含范围校验
    LDNDAPI static ll::Expected<> validateCreateSub(
        LandRegistry&                registry,
        Player&                      player,
        std::shared_ptr<Land> const& parent,
        LandAABB const&              range
    );

    /// 校验领地范围调整的前置条件
    LDNDAPI static ll::Expected<>
    validateResize(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land);

    /// 校验领地范围调整条件，包含新范围校验
    LDNDAPI static ll::Expected<>
    validateResize(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land, LandAABB const& newRange);

    /// 校验领地删除条件，返回退款结算
    LDNDAPI static ll::Expected<LandRefundSettlement> validateDelete(
        LandRegistry&                registry,
        service::LandPriceService&   price,
        Player&                      player,
        std::shared_ptr<Land> const& land,
        LandRemovalPolicy            policy
    );

    /// 校验转为无主领地条件，返回退款结算
    LDNDAPI static ll::Expected<LandRefundSettlement> validateSetOwnerless(
        LandRegistry&                registry,
        service::LandPriceService&   price,
        Player&                      player,
        std::shared_ptr<Land> const& land
    );

    /// 校验领地转让条件
    LDNDAPI static ll::Expected<> validateTransfer(
        LandRegistry&                registry,
        Player&                      player,
        std::shared_ptr<Land> const& land,
        mce::UUID const&             target
    );

    /// 校验添加领地成员条件
    LDNDAPI static ll::Expected<> validateAddMember(
        LandRegistry&                registry,
        Player&                      player,
        std::shared_ptr<Land> const& land,
        mce::UUID const&             target
    );

    /// 校验移除领地成员条件
    LDNDAPI static ll::Expected<> validateRemoveMember(
        LandRegistry&                registry,
        Player&                      player,
        std::shared_ptr<Land> const& land,
        mce::UUID const&             target
    );

    /// 校验领地名称
    LDNDAPI static ll::Expected<>
    validateSetName(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land, std::string_view name);

    /// 校验修改领地权限表条件
    LDNDAPI static ll::Expected<>
    validateSetPermTable(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land);

    /// 校验设置领地传送点条件
    LDNDAPI static ll::Expected<> validateSetTeleportPos(
        LandRegistry&                registry,
        Player&                      player,
        std::shared_ptr<Land> const& land,
        Vec3 const&                  point
    );

    /// 校验退款条件并计算退款结算
    LDNDAPI static ll::Expected<LandRefundSettlement>
    validateRefund(service::LandPriceService& price, std::shared_ptr<Land> const& land, bool recursive);

    /// 校验领地处于有效租赁状态
    LDNDAPI static ll::Expected<> validateLeasedLand(std::shared_ptr<Land> const& land);

    /// 校验租赁天数
    LDNDAPI static ll::Expected<> validateLeaseDuration(int days);

    /// 校验续租天数
    LDNDAPI static ll::Expected<> validateRenewDuration(int days);

    /// 校验租赁领地创建条件
    LDNDAPI static ll::Expected<>
    validateCreateLeasedLand(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land, int days);

    /// 校验租赁续租条件
    LDNDAPI static ll::Expected<>
    validateRenewLease(LandRegistry& registry, Player& player, std::shared_ptr<Land> const& land, int days);

    /// 校验强制冻结条件
    LDNDAPI static ll::Expected<> validateFreezeLease(std::shared_ptr<Land> const& land);

    /// 校验强制回收条件
    LDNDAPI static ll::Expected<> validateRecycleLease(std::shared_ptr<Land> const& land);

    /// 校验租赁开始时间
    LDNDAPI static ll::Expected<> validateLeaseStartAt(std::shared_ptr<Land> const& land, time_t startAt);

    /// 校验租赁结束时间
    LDNDAPI static ll::Expected<> validateLeaseEndAt(std::shared_ptr<Land> const& land, time_t endAt);

    /// 校验转为买断制条件
    LDNDAPI static ll::Expected<>
    validateToBought(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land);

    /// 校验转为租赁条件
    LDNDAPI static ll::Expected<>
    validateToLeased(LandRegistry& registry, mce::UUID const& uuid, std::shared_ptr<Land> const& land, int days);

    /// 校验清理过期领地的天数
    LDNDAPI static ll::Expected<> validateCleanExpiredDays(int daysOverdue);

    /// 校验领地处于买断制
    LDNDAPI static ll::Expected<> validateBoughtLand(std::shared_ptr<Land> const& land);

    /// 校验父子领地关系
    LDNDAPI static ll::Expected<>
    validateSubLandRelation(std::shared_ptr<Land> const& parent, std::shared_ptr<Land> const& sub);
};

} // namespace land
