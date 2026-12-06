#pragma once
#include "pland/Global.h"
#include "pland/selector/ISelector.h"
#include "pland/selector/SelectorId.h"

#include "mc/deps/ecs/WeakEntityRef.h"

namespace land {


class SelectorBase : public ISelector {
    SelectorId    id_{};
    WeakEntityRef entityRef_{};
    bool          valid_{false};

    friend class SelectorManager;

protected:
    LDAPI explicit SelectorBase(Player& player);
    LDAPI ~SelectorBase() override;

    LDAPI               SelectorBase(SelectorBase&&) noexcept;
    LDAPI SelectorBase& operator=(SelectorBase&&) noexcept;

public:
    SelectorBase(SelectorBase const&)            = delete;
    SelectorBase& operator=(SelectorBase const&) = delete;

    LDAPI void invalidate() override;

    LDNDAPI bool isValid() const override; // return valid_;

    LDNDAPI Player* getPlayer() const final;

    LDNDAPI SelectorId getId() const final;
};

using SharedSelector = std::shared_ptr<SelectorBase>;


} // namespace land