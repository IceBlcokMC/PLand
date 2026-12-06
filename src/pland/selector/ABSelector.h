#pragma once
#include "pland/Global.h"
#include "pland/selector/SelectorBase.h"

#include <memory>
#include <type_traits>

namespace mce {
class UUID;
}

namespace land {

class LandAABB;

class [[deprecated("Use TwoPointSelector instead")]] ABSelector : public SelectorBase {
public:
    explicit ABSelector(Player& player, LandDimid dimid, bool is3D);
    ~ABSelector() override;

    LandDimid               getDimensionId() const;
    std::optional<BlockPos> getPointA() const;
    std::optional<BlockPos> getPointB() const;

    void setPointA(BlockPos const& point);
    void setPointB(BlockPos const& point);
    void setYRange(int start, int end);

    void checkAndSwapY();

    bool isPointASet() const;
    bool isPointBSet() const;
    bool isPointABSet() const;
    bool is3D() const;

    std::optional<LandAABB> newLandAABB() const;

    /**
     * @brief 当 A 点被设置时触发
     */
    virtual void onPointASet() /* = 0 */;

    /**
     * @brief 当 B 点被设置时触发
     */
    virtual void onPointBSet() /* = 0 */;

    /**
     * @brief 当 A 点被更新时触发
     * @note 比如：当玩家选择点后，不合适又更新了点
     */
    virtual void onPointAUpdated() /* = 0 */;

    /**
     * @brief 当 B 点被更新时触发
     */
    virtual void onPointBUpdated() /* = 0 */;

    /**
     * @brief 当 A 点和 B 点都设置后触发
     * @warning 此函数可能会触发多次，例如：玩家多次 update a/b 点
     */
    virtual void onPointABSet();

    /**
     * @brief 当 A 点和 B 点都设置后触发
     * @note 当 a 和 b 点都设置后，会向玩家确认坐标，当玩家确认坐标后此函数会被调用
     * @warning 此函数可能会触发多次
     */
    virtual void onPointConfirmed();

public: /// ISelector
    bool matchesToolType(HashedString const& toolTypeName) const override;

    void selectNext(Player& player, BlockPos const& p) override;

    void tick() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

static_assert(std::is_abstract_v<ABSelector> == false);

} // namespace land