#pragma once
#include <concepts>
#include <memory>

#include "mc/deps/core/string/HashedString.h"

class BlockPos;
class Player;

namespace land {

struct SelectorId;

class ISelector {
public:
    ISelector(ISelector const&)            = delete;
    ISelector& operator=(ISelector const&) = delete;
    ISelector(ISelector&&)                 = default;
    ISelector& operator=(ISelector&&)      = default;

    ISelector()          = default;
    virtual ~ISelector() = default;

    /**
     * 使选区实例无效
     */
    virtual void invalidate() = 0;

    /**
     * 检查当前选区实例是否有效
     * @return 是否有效
     * @note 此函数仅用于判断选区实例的有效性，不含玩家是否在线等
     */
    [[nodiscard]] virtual bool isValid() const = 0;

    /**
     * 获取当前选区实例的 ID (由 SelectorManager 分配)
     */
    [[nodiscard]] virtual SelectorId getId() const = 0;

    /**
     * 获取当前选区实例绑定的玩家
     */
    [[nodiscard]] virtual Player* getPlayer() const = 0;

    /**
     * 检查当前选区实例是否匹配指定工具类型
     */
    [[nodiscard]] virtual bool matchesToolType(HashedString const& toolTypeName) const = 0;

    /**
     * 选择下一个方块
     * @param player 玩家
     * @param p 选中的方块坐标
     * @note SelectorManager 已处理防抖
     */
    virtual void selectNext(Player& player, BlockPos const& p) = 0;

    /**
     * 心跳函数
     * @note 约 20 tick 触发一次
     */
    virtual void tick() = 0;


    template <std::derived_from<ISelector> T>
    [[nodiscard]] inline T* as() {
        return dynamic_cast<T*>(this);
    }

    template <std::derived_from<ISelector> T>
    [[nodiscard]] inline bool isA() const {
        return dynamic_cast<T const*>(this) != nullptr;
    }

    template <std::derived_from<ISelector> T, typename... Args>
    [[nodiscard]] inline static std::shared_ptr<T> make(Args&&... args) {
        return std::make_shared<T>(std::forward<Args>(args)...);
    }
};


} // namespace land
