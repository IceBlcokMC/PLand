#pragma once
#include "pland/Global.h"

#include "ll/api/Expected.h"

#include <ll/api/coro/Generator.h>

#include <memory>
#include <unordered_set>
#include <vector>

namespace land {

class Land;
class LandRegistry;

/**
 * 子领地层级操作。
 *
 * 无状态：所有操作所需的注册表由调用方传入。
 *
 * @note 子领地分为 3 种状态:
 * @note 父领地：(根领地) 作为整个领地树的根节点（没有父领地、有子领地）
 * @note 混合领地：同时包含子领地和普通领地（同时拥有父领地和子领地）
 * @note 子领地：领地树的末端（即：拥有父领地、没有子领地）
 */
class LandHierarchy {
public:
    LandHierarchy() = delete;

    /**
     * 创建子领地关系
     * @note sub 必须为新创建的普通领地，被 parent 完整包含
     * @note 成功后维护 parent 与 sub 的嵌套层级和根领地缓存
     */
    LDNDAPI static ll::Expected<>
    attachSubLand(LandRegistry& registry, std::shared_ptr<Land> const& parent, std::shared_ptr<Land> const& sub);

    /**
     * 仅仅移除一个子领地（将其从父领地剥离并删除）
     * @note 仅接受 isSubLand() == true 的领地
     * @note 被删除的目标领地必须为领地树的末端，不支持混合领地、根领地
     */
    LDNDAPI static ll::Expected<> deleteSubLand(LandRegistry& registry, std::shared_ptr<Land> const& sub);

    /**
     * 删除当前领地,并递归删除此领地下的所有子领地
     * @note 仅接受 isParentLand() || isMixLand() == true 的领地
     */
    LDNDAPI static ll::Expected<> deleteLandRecursive(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * 删除父领地，并将所有子领地晋升为普通领地
     * @note 仅接受 isParentLand() == true 的领地
     * @note 晋升后重建各子树的层级与根领地缓存
     */
    LDNDAPI static ll::Expected<>
    deleteParentLandAndPromoteChildren(LandRegistry& registry, std::shared_ptr<Land> const& parent);

    /**
     * 删除一个混合领地（有父有子），并将其子领地移交给爷爷领地
     * @note 仅接受 isMixLand() == true 的领地
     * @note 移交后重建各子树的层级与根领地缓存
     */
    LDNDAPI static ll::Expected<>
    deleteMixLandAndTransferChildren(LandRegistry& registry, std::shared_ptr<Land> const& mixLand);

    /**
     * @brief 获取父领地
     */
    LDNDAPI static std::shared_ptr<Land> getParentLand(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * @brief 获取子领地
     */
    LDNDAPI static std::vector<std::shared_ptr<Land>>
    getSubLands(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * @brief 获取当前领地到最顶层领地的层级深度
     * @return 根领地返回 0，其子领地依次递增
     * @note 优先读取层级缓存，缓存未初始化时回退 parent 链遍历
     */
    LDNDAPI static int getNestedLevel(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * 更新领地子树的缓存层级与根领地缓存
     * @param registry 领地注册表
     * @param root 根领地(从此领地往下修改)
     * @param rootLevel 根领地层级
     * @note 根领地缓存规则：普通领地为 INVALID_LAND_ID；父领地为自身 ID；子领地为所属根领地 ID
     */
    LDAPI static void updateNestedLevels(LandRegistry& registry, std::shared_ptr<Land> const& root, int rootLevel);

    /**
     * @brief 获取根领地(即最顶层的普通领地 isOrdinaryLand() == true)
     * @note 优先使用子领地的根领地缓存直接定位，缓存无效或未初始化时回退 parent 链遍历
     */
    LDNDAPI static std::shared_ptr<Land> getRootLand(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * @brief 获取从当前领地的根领地出发的所有子领地（包含根和当前领地）
     */
    LDNDAPI static std::unordered_set<std::shared_ptr<Land>>
    getFamilyTree(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * @note 遍历领地的所有下级子领地(包含自身)
     */
    LDNDAPI static ll::coro::Generator<std::shared_ptr<Land>>
    iterateDescendants(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * @note 遍历领地的所有上级父领地(包含自身)
     */
    LDNDAPI static ll::coro::Generator<std::shared_ptr<Land>>
    iterateAncestors(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * @brief 获取当前领地及其所有上级父领地（包含自身）
     */
    LDNDAPI static std::unordered_set<std::shared_ptr<Land>>
    getSelfAndAncestors(LandRegistry& registry, std::shared_ptr<Land> const& land);

    /**
     * @brief 获取当前领地及其所有下级子领地（包含自身）
     */
    LDNDAPI static std::unordered_set<std::shared_ptr<Land>>
    getSelfAndDescendants(LandRegistry& registry, std::shared_ptr<Land> const& land);
};

} // namespace land
