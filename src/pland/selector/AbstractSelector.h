#pragma once
#include <concepts>
#include <string>

class BlockPos;
class Player;

namespace land {

class AbstractSelector {
public:
    AbstractSelector(AbstractSelector const&)            = delete;
    AbstractSelector& operator=(AbstractSelector const&) = delete;
    AbstractSelector(AbstractSelector&&)                 = default;
    AbstractSelector& operator=(AbstractSelector&&)      = default;

    AbstractSelector() = default;

    virtual ~AbstractSelector() = default;

    // 获取此选区实例关联的玩家
    virtual Player* getPlayer() const = 0;

    // 判断是否是指定的选区工具
    virtual bool isSpecifiedSelectTool(std::string const& typeName) const = 0;

    // 选择下一个点(已防抖)
    virtual void selectNext(Player& player, BlockPos const& p) = 0;

    virtual void tick() = 0;

    // 判断当前选区实例是否有效
    // SelectorManager 会在调用其它虚函数前检查此函数
    // 如果选区实例无效，SelectorManager 将会跳过 tick 广播并销毁选区实例
    [[nodiscard]] inline virtual bool isValid() const { return true; }

    template <std::derived_from<AbstractSelector> T>
    [[nodiscard]] inline T* as() {
        return dynamic_cast<T*>(this);
    }
};

} // namespace land