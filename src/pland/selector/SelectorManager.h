#pragma once
#include "pland/Global.h"
#include <concepts>
#include <memory>

class Player;

namespace land {

class ISelector;
class SelectorBase;
struct SelectorId;

/**
 * @brief 选区管理器
 */
class SelectorManager final {
    struct Impl;
    std::unique_ptr<Impl> impl{nullptr};

    LDNDAPI SelectorId startSelectionImpl(Player& player, std::shared_ptr<SelectorBase> selector);

public:
    LD_DISABLE_COPY_AND_MOVE(SelectorManager);

    explicit SelectorManager();
    ~SelectorManager();

    // 玩家是否正在选区 & 是否有选区任务
    LDNDAPI bool hasSelector(SelectorId id) const;
    LDNDAPI bool isSelecting(mce::UUID const& uuid) const;
    LDNDAPI bool isSelecting(Player& player) const;

    // 获取选区任务
    LDNDAPI std::shared_ptr<SelectorBase> getSelector(SelectorId id) const;
    LDNDAPI std::shared_ptr<SelectorBase> getSelector(mce::UUID const& uuid) const;
    LDNDAPI std::shared_ptr<SelectorBase> getSelector(Player& player) const;

    // 开始选区
    template <std::derived_from<SelectorBase> T>
    [[nodiscard]] auto startSelection(Player& player, std::shared_ptr<T> selector) {
        return startSelectionImpl(player, std::move(selector));
    }

    // 停止选区
    LDAPI void stopSelection(SelectorId id);
    LDAPI void stopSelection(mce::UUID const& uuid);
    LDAPI void stopSelection(Player& player);

    using ForEachFunc = std::function<bool(std::shared_ptr<SelectorBase> const&)>;
    LDAPI void forEach(ForEachFunc const& func) const;
};


} // namespace land