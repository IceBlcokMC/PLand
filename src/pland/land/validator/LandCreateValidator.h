#pragma once
#include "pland/Global.h"
#include "pland/aabb/LandAABB.h"

#include "ll/api/Expected.h"

#include <memory>
#include <optional>

namespace land {

class Land;
class LandRegistry;

/**
 * @brief 领地创建验证器
 * @note 仅校验领地范围与层级合法性，玩家与权限等策略检查由 LandPolicy 负责。
 * @note 失败时返回 LandCreateError，文案由展示方按语言生成。
 */
class LandCreateValidator {
public:
    LandCreateValidator() = delete;

public:
    /**
     * 验证创建普通领地
     * @param registry 领地注册表
     * @param land 创建的领地对象
     */
    LDNDAPI static ll::Expected<> validateCreateOrdinary(LandRegistry& registry, std::shared_ptr<Land> const& land);

    LDNDAPI static ll::Expected<>
    validateChangeRange(LandRegistry& registry, std::shared_ptr<Land> const& land, LandAABB const& newRange);

    LDNDAPI static ll::Expected<> validateCreateLeased(LandRegistry& registry, std::shared_ptr<Land> const& land);

    LDNDAPI static ll::Expected<>
    validateCreateSub(LandRegistry& registry, std::shared_ptr<Land> const& parent, LandAABB const& subRange);

public:
    /**
     * @brief 确保领地不在禁止范围内
     */
    LDNDAPI static ll::Expected<> ensureLandNotInForbiddenRange(LandAABB const& range, LandDimid dimid);

    /**
     * @brief 确保领地不在仅租赁区域内
     */
    LDNDAPI static ll::Expected<> ensureLandNotInLeaseOnlyRange(LandAABB const& range, LandDimid dimid);

    /**
     * @brief 确保领地范围合法（尺寸、高度）
     */
    LDNDAPI static ll::Expected<> ensureLandRangeLegal(LandAABB const& range, LandDimid dimid, bool is3D);

    /**
     * @brief 确保领地范围无冲突
     * @param newRange 新范围，若为空则使用 land 的范围
     */
    LDNDAPI static ll::Expected<> ensureLandRangeNoConflict(
        LandRegistry&                registry,
        std::shared_ptr<Land> const& land,
        std::optional<LandAABB>      newRange = std::nullopt
    );

    /**
     * @brief 确保子领地位置合法(相对于父领地)
     * @param registry 领地注册表
     * @param parent 父领地
     * @param subRange 子领地
     * @note 满足下列所有条件:
     * @note 1. 子领地必须完全包含于父领地范围内。
     * @note 2. 子领地不能与父领地的其它子孙领地冲突（除直系父领地）。
     * @note 3. 子领地与其它家族成员的距离不能小于最小间距要求。
     */
    LDNDAPI static ll::Expected<>
    ensureSubLandPositionLegal(LandRegistry& registry, std::shared_ptr<Land> const& parent, LandAABB const& subRange);
};


} // namespace land
