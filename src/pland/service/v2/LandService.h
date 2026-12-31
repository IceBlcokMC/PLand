#pragma once
#include "pland/Global.h"
#include "pland/math/LandAABB.h"

#include "ll/api/Expected.h"

#include "IService.h"
#include "pland/land/LandBuySettlement.h"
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

class LandPriceService;

/**
 * @brief 领地业务服务，供脚本引擎与 C++ SDK 使用。
 *
 * @note 只执行显式传入数据的操作，不启动选区或界面。
 */
class LandService final : public IService {
    struct Impl;
    std::unique_ptr<Impl> impl;

public:
    LandService(PLand& mod, LandPriceService& price);
    ~LandService() override;

    LD_DISABLE_COPY_AND_MOVE(LandService);

    /**
     * @brief 判断指定 UUID 是否可管理该领地。
     */
    LDNDAPI bool canManageLand(mce::UUID const& uuid, std::shared_ptr<Land> const& land) const;

    /**
     * @brief 判断玩家当前是否满足创建普通领地的条件。
     *
     * @note 仅做策略前置检查，不校验领地范围。
     */
    LDNDAPI bool canCreateLand(Player& player, bool is3D) const;

    /**
     * @brief 判断玩家当前是否可在指定父领地下创建子领地。
     *
     * @note 仅做策略前置检查，不校验领地范围。
     */
    LDNDAPI bool canCreateSubLand(Player& player, std::shared_ptr<Land> const& parent) const;

    /**
     * @brief 判断玩家当前是否可调整该领地的范围。
     */
    LDNDAPI bool canResizeLand(Player& player, std::shared_ptr<Land> const& land) const;

    /**
     * @brief 判断玩家当前是否可按给定策略删除该领地。
     */
    LDNDAPI bool canDeleteLand(Player& player, std::shared_ptr<Land> const& land, LandRemovalPolicy policy) const;

    /**
     * @brief 计算领地退款结算信息。
     *
     * @note 仅计算，不执行退款。
     */
    LDNDAPI ll::Expected<LandRefundSettlement>
            getRefundSettlement(std::shared_ptr<Land> const& land, bool recursive = false) const;

    /**
     * @brief 计算调整范围的结算信息（新总价、补退类型与差额）。
     *
     * @note 仅计算，不修改领地范围，也不执行扣款或退款。
     */
    LDNDAPI ll::Expected<LandResizeSettlement>
            getResizeSettlement(Player& player, std::shared_ptr<Land> const& land, LandAABB newRange) const;

    /**
     * @brief 校验并注册普通领地。
     *
     * @note 使用 Land 自身的 owner 做策略校验，不扣除费用，也不发布购买事件。
     */
    LDNDAPI ll::Expected<> registerOrdinaryLand(std::shared_ptr<Land> const& land);

    /**
     * @brief 校验并注册子领地。
     *
     * @note 校验父子关系后挂接到父领地，不扣除费用，也不发布购买事件。
     */
    LDNDAPI ll::Expected<> registerSubLand(std::shared_ptr<Land> const& parent, std::shared_ptr<Land> const& sub);

    /**
     * @brief 计算普通领地购买结算信息。
     *
     * @param payerUuid 付款玩家 UUID（不是操作玩家）
     * @note 仅计算价格，不校验可创建性，不扣费，也不修改领地。
     */
    LDNDAPI ll::Expected<LandBuySettlement>
            getOrdinaryLandSettlement(std::shared_ptr<Land> const& land, mce::UUID const& payerUuid) const;

    /**
     * @brief 计算子领地购买结算信息。
     *
     * @param payerUuid 付款玩家 UUID（不是操作玩家）
     * @note 仅计算价格，不校验可创建性，不扣费，也不修改领地。
     */
    LDNDAPI ll::Expected<LandBuySettlement>
            getSubLandSettlement(std::shared_ptr<Land> const& sub, mce::UUID const& payerUuid) const;

    /**
     * @brief 按结算对象购买已构造的普通领地。
     *
     * @param player 操作玩家，用于发布购买事件
     * @param settlement 购买结算对象，包含付款玩家与金额
     * @note 按 settlement.payerUuid 扣费；校验通过后入库并发布购买事件，入库失败会回滚扣费。
     */
    LDNDAPI ll::Expected<>
            buyOrdinaryLand(Player& player, std::shared_ptr<Land> const& land, LandBuySettlement const& settlement);

    /**
     * @brief 按结算对象购买已构造的子领地。
     *
     * @param player 操作玩家，用于父领地权限校验与购买事件
     * @param settlement 购买结算对象，包含付款玩家与金额
     * @param copyParentPermTable 是否将父领地权限表快照复制到子领地
     * @note 按 settlement.payerUuid 扣费；校验通过后挂接并发布购买事件，挂接失败会回滚扣费。
     * @note 权限表为非继承模型：为 true 时仅创建时复制一份快照，之后父子权限表互不影响。
     */
    LDNDAPI ll::Expected<> buySubLand(
        Player&                      player,
        std::shared_ptr<Land> const& parent,
        std::shared_ptr<Land> const& sub,
        LandBuySettlement const&     settlement,
        bool                         copyParentPermTable = false
    );

    /**
     * @brief 为玩家购买普通领地。
     *
     * @note 按范围构造默认 Land（owner 为操作玩家），内部获取结算对象并走购买流程。
     */
    LDNDAPI ll::Expected<std::shared_ptr<Land>> buyOrdinaryLand(Player& player, LandAABB range, bool is3D);

    /**
     * @brief 为玩家购买子领地。
     *
     * @param copyParentPermTable 是否将父领地权限表快照复制到新子领地
     * @note 按范围构造默认子领地（3D，owner 跟随父领地），内部获取结算对象并走购买流程。
     * @note 权限表为非继承模型：为 true 时仅创建时复制一份快照，之后父子权限表互不影响。
     */
    LDNDAPI ll::Expected<std::shared_ptr<Land>>
    buySubLand(Player& player, std::shared_ptr<Land> const& parent, LandAABB range, bool copyParentPermTable = false);

    /**
     * @brief 调整领地范围并结算差价。
     *
     * @note 范围变大时补款，变小时退款；经济结算失败时不会修改领地范围。
     */
    LDNDAPI ll::Expected<> resizeLand(Player& player, std::shared_ptr<Land> const& land, LandAABB newRange);

    /**
     * @brief 按指定策略删除领地并结算退款。
     *
     * @note 退款失败时不会删除领地。
     */
    LDNDAPI ll::Expected<> deleteLand(Player& player, std::shared_ptr<Land> land, LandRemovalPolicy policy);

    /**
     * @brief 修改领地名称。
     */
    LDNDAPI ll::Expected<> setLandName(Player& player, std::shared_ptr<Land> const& land, std::string name);

    /**
     * @brief 替换领地权限表。
     */
    LDNDAPI ll::Expected<>
            setLandPermTable(Player& player, std::shared_ptr<Land> const& land, LandPermTable const& permTable);

    /**
     * @brief 设置领地传送点。
     *
     * @note 传送点坐标必须位于领地范围内。
     */
    LDNDAPI ll::Expected<> setLandTeleportPos(Player& player, std::shared_ptr<Land> const& land, Vec3 point);

    /**
     * @brief 将领地转为无主领地并结算退款。
     *
     * @note 是否保留成员由配置决定。
     */
    LDNDAPI ll::Expected<> setLandOwnerless(Player& player, std::shared_ptr<Land> const& land);

    /**
     * @brief 将领地转让给目标玩家。
     */
    LDNDAPI ll::Expected<> transferLand(Player& player, std::shared_ptr<Land> const& land, Player& target);
    LDNDAPI ll::Expected<> transferLand(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target);

    /**
     * @brief 添加领地成员。
     */
    LDNDAPI ll::Expected<> addMember(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target);

    /**
     * @brief 移除领地成员。
     */
    LDNDAPI ll::Expected<> removeMember(Player& player, std::shared_ptr<Land> const& land, mce::UUID const& target);

protected:
    ll::Expected<> init() override;
    ll::Expected<> teardown() override;
    ll::Expected<> reload() override;
};

} // namespace land::service
