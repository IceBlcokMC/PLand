#pragma once
#include "pland/Global.h"
#include "pland/aabb/LandAABB.h"

#include "ll/api/Expected.h"

#include "IService.h"
#include "pland/land/LandResizeSettlement.h"
#include "pland/land/policy/LandPolicy.h"

#include <mc/deps/core/math/Vec3.h>

#include <mc/platform/UUID.h>

#include <memory>
#include <string>

class Player;
namespace mce {
class UUID;
}

namespace land {
class Land;
class PLand;
struct LandPermTable;
} // namespace land

namespace land::service {

class LandHierarchyService;
class LandPriceService;

/**
 * 领地业务服务，供脚本引擎与 C++ SDK 使用。
 *
 * 只执行显式传入数据的操作，不启动选区或界面。
 */
class LandService final : public IService {
    struct Impl;
    std::unique_ptr<Impl> impl;

public:
    LandService(PLand& mod, LandHierarchyService& hierarchy, LandPriceService& price);
    ~LandService() override;

    LD_DISABLE_COPY_AND_MOVE(LandService);

    /// 判断指定 UUID 是否可管理该领地（领地主或管理员）
    LDNDAPI bool canManageLand(mce::UUID const& uuid, std::shared_ptr<Land> const& land) const;

    /// 判断玩家当前是否满足创建普通领地的条件（范围相关校验由 createOrdinaryLand 执行）
    LDNDAPI bool canCreateLand(Player& player, bool is3D) const;

    /// 判断玩家当前是否可在指定父领地下创建子领地（范围相关校验由 createSubLand 执行）
    LDNDAPI bool canCreateSubLand(Player& player, std::shared_ptr<Land> const& parent) const;

    /// 判断玩家当前是否可调整该领地的范围
    LDNDAPI bool canResizeLand(Player& player, std::shared_ptr<Land> const& land) const;

    /// 判断玩家当前是否可按给定策略删除该领地
    LDNDAPI bool canDeleteLand(Player& player, std::shared_ptr<Land> const& land, LandRemovalPolicy policy) const;

    /// 计算领地退款结算信息（收款玩家与金额）；领地主人不在线或不可退款时返回错误，无需退款时金额为 0
    LDNDAPI ll::Expected<LandRefundSettlement>
            getRefundSettlement(std::shared_ptr<Land> const& land, bool recursive = false) const;

    /// 计算调整范围的结算信息（新总价、补退类型与差额），不执行扣款或修改
    LDNDAPI ll::Expected<LandResizeSettlement>
            getResizeSettlement(Player& player, std::shared_ptr<Land> const& land, LandAABB newRange) const;

    /// 为玩家创建普通领地，按当前配置计价并结算，成功后发布购买事件
    LDNDAPI ll::Expected<std::shared_ptr<Land>> createOrdinaryLand(Player& player, LandAABB range, bool is3D);

    /// 为玩家在父领地下创建子领地，按当前配置计价并结算，成功后发布购买事件
    LDNDAPI ll::Expected<std::shared_ptr<Land>>
            createSubLand(Player& player, std::shared_ptr<Land> const& parent, LandAABB range);

    /// 为玩家调整普通领地范围并结算差价，成功后发布范围变更事件
    LDNDAPI ll::Expected<> resizeLand(Player& player, std::shared_ptr<Land> const& land, LandAABB newRange);

    /// 为玩家删除领地，按策略处理子领地，并结算退款
    LDNDAPI ll::Expected<> deleteLand(Player& player, std::shared_ptr<Land> land, LandRemovalPolicy policy);

    /// 为玩家修改领地名称，校验后发布名称变更事件
    LDNDAPI ll::Expected<> setLandName(Player& player, std::shared_ptr<Land> const& land, std::string name);

    /// 为玩家替换领地权限表
    LDNDAPI ll::Expected<>
            setLandPermTable(Player& player, std::shared_ptr<Land> const& land, LandPermTable const& permTable);

    /// 为玩家设置领地传送点，要求该点位于领地范围内
    LDNDAPI ll::Expected<> setLandTeleportPos(Player& player, std::shared_ptr<Land> const& land, Vec3 point);

    /// 将领地转为无主，必要时退还购买费用并清理成员
    LDNDAPI ll::Expected<> setLandOwnerless(Player& player, std::shared_ptr<Land> const& land);

    /// 将领地转让给目标玩家
    LDNDAPI ll::Expected<> transferLand(Player& player, std::shared_ptr<Land> const& land, Player& target);
    LDNDAPI ll::Expected<> transferLand(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target);

    /// 添加领地成员
    LDNDAPI ll::Expected<> addMember(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target);

    /// 移除领地成员
    LDNDAPI ll::Expected<> removeMember(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target);

protected:
    ll::Expected<> init() override;
    ll::Expected<> teardown() override;
    ll::Expected<> reload() override;
};

} // namespace land::service
