#include "SelectorBase.h"

#include <mc/world/actor/player/Player.h>

namespace land {

SelectorBase::SelectorBase(Player& player) : entityRef_(player.getEntityContext().getWeakRef()) {}
SelectorBase::~SelectorBase() = default;

SelectorBase::SelectorBase(SelectorBase&&) noexcept            = default;
SelectorBase& SelectorBase::operator=(SelectorBase&&) noexcept = default;

void SelectorBase::invalidate() { valid_ = false; }

bool SelectorBase::isValid() const { return valid_; }

Player* SelectorBase::getPlayer() const { return entityRef_.tryUnwrap<Player>(); }

SelectorId SelectorBase::getId() const { return id_; }

} // namespace land