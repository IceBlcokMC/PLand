#pragma once
#include "pland/Global.h"
#include "pland/selector/SelectorBase.h"

#include <mc/deps/core/math/Color.h>

#include <memory>
#include <optional>

namespace land {
class LandAABB;
}
class BlockPos;

namespace land {

class TwoPointSelector : public SelectorBase {
public:
    struct Options {
        /// 选区完成后是否渲染范围
        /// 如果 bindDimension 未配置，则默认使用玩家当前维度
        bool renderBoxOnCompleted{true};

        /// 渲染框颜色(未设置则使用白色)
        /// 需要先开启 renderBoxOnCompleted，否则无效
        std::optional<mce::Color> renderBoxColor{std::nullopt};

        /// 绑定的维度
        /// 此项影响 renderBoxOnCompleted 和 strictDimensionSelection
        std::optional<int> bindDimension{std::nullopt};

        /// 严格维度选择(未设置则任意维度均可选点)
        /// 此项需要与 bindDimension 一起使用，否则按宽松处理
        bool strictDimensionSelection{false};


        /// 绑定的工具类型(未设置则任意工具均可选点)
        std::optional<HashedString> bindToolType{std::nullopt};

        /// 主标题文本(留空则不显示)
        std::optional<std::string> mainTitleText{std::nullopt};

        /// 副标题文本(留空则不显示)
        std::optional<std::string> subTitleText{std::nullopt};

        /// Actionbar 文本(留空则不显示)
        std::optional<std::string> actionbarText{std::nullopt};

        inline Options() {}
    };

    LDNDAPI explicit TwoPointSelector(Player& player, Options const& options = {});
    LDAPI ~TwoPointSelector() override;

    LDAPI TwoPointSelector(TwoPointSelector&&) noexcept;

    LDAPI TwoPointSelector& operator=(TwoPointSelector&&) noexcept;

    TwoPointSelector(TwoPointSelector const&)            = delete;
    TwoPointSelector& operator=(TwoPointSelector const&) = delete;

public: // apis
    LDAPI void invalidate() override;

    LDNDAPI bool point1HasValue() const;
    LDNDAPI bool point2HasValue() const;
    LDNDAPI bool isCompleted() const;

    LDAPI void setPoint1(BlockPos const& p);
    LDAPI void setPoint2(BlockPos const& p);

    LDNDAPI std::optional<BlockPos> const& getPoint1() const;
    LDNDAPI std::optional<BlockPos> const& getPoint2() const;

    LDNDAPI bool isRenderBoxOnCompleted() const;
    LDAPI void   setRenderBoxOnCompleted(bool v);

    LDNDAPI std::optional<mce::Color> const& getRenderBoxColor() const;
    LDAPI void                               setRenderBoxColor(std::optional<mce::Color> v);

    LDNDAPI std::optional<int> const& getBindDimension() const;
    LDAPI void                        setBindDimension(std::optional<int> v);

    LDNDAPI bool isStrictDimensionSelection() const;
    LDAPI void   setStrictDimensionSelection(bool v);

    LDNDAPI std::optional<HashedString> const& getBindToolType() const;
    LDAPI void                                 setBindToolType(std::optional<HashedString> v);

    LDNDAPI std::optional<std::string> getMainTitleText() const;
    LDAPI void                         setMainTitleText(std::optional<std::string> const& v);

    LDNDAPI std::optional<std::string> getSubTitleText() const;
    LDAPI void                         setSubTitleText(std::optional<std::string> const& v);

    LDNDAPI std::optional<std::string> getActionbarText() const;
    LDAPI void                         setActionbarText(std::optional<std::string> const& v);

    /**
     * 将两个对角点转换为 LandAABB
     * @param canonicalizeInplace 是否原地规范化(p1 < p2)
     */
    LDNDAPI std::optional<LandAABB> toLandAABB(bool canonicalizeInplace) const;

public: // signals
    /**
     * 当点 1 位置发生变化时触发
     * @param isUpdate true: 点更新, false: 点设置
     */
    LDAPI virtual void onPoint1Changed(BlockPos const& p, bool isUpdate) = 0;

    /**
     * 当点 2 位置发生变化时触发
     * @param isUpdate true: 点更新, false: 点设置
     */
    LDAPI virtual void onPoint2Changed(BlockPos const& p, bool isUpdate) = 0;

    /**
     * 当两点都设置完成时触发
     */
    LDAPI virtual void onCompleted() = 0;

    /**
     * 当选区已经处于 Completed 状态时，如果玩家继续触发 selectNext，派生类可借此捕获交互
     * 默认行为：什么都不做
     */
    LDAPI virtual void onInteractionPostCompleted(Player& player [[maybe_unused]], BlockPos const& p [[maybe_unused]]) {
    }

public: // overrides
    LDNDAPI bool matchesToolType(HashedString const& toolTypeName) const final;

    LDAPI void selectNext(Player& player, BlockPos const& p) final;

    /// 此函数处理标题和动作栏的显示
    LDAPI void tick() override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace land