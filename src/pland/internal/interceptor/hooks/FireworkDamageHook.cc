#include "HookRegistry.h"
#include "pland/internal/interceptor/EventInterceptor.h"
#include "pland/internal/interceptor/helper/InterceptorHelper.h"

#include "ll/api/memory/Hook.h"
#include "mc/platform/UUID.h"
#include "mc/world/actor/ActorDamageSource.h"
#include "mc/world/actor/ActorHurtResult.h"
#include "mc/world/actor/HurtParameters.h"
#include "mc/world/actor/Mob.h"
#include "mc/world/actor/item/FireworksRocketActor.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/Level.h"

#include <absl/container/flat_hash_map.h>

namespace land::internal::interceptor {
namespace {

// #245
absl::flat_hash_map<Actor const*, mce::UUID> sFireworkShooters;
} // namespace

LL_TYPE_INSTANCE_HOOK(
    FireworkInitHook,
    ll::memory::HookPriority::Normal,
    FireworksRocketActor,
    &FireworksRocketActor::init,
    void,
    Level&             level,
    Vec3 const&        pos,
    CompoundTag const& rocketUserData,
    Vec3 const&        dir,
    ActorUniqueID      attachedEntity,
    bool               isProjectile
) {
    auto* spawner = this->mInitParams->mOther;
    if (spawner && spawner->getEntityTypeId() == ActorType::Player) {
        sFireworkShooters.insert_or_assign(this, static_cast<Player*>(spawner)->getUuid());
    } else {
        sFireworkShooters.erase(this);
    }
    origin(level, pos, rocketUserData, dir, attachedEntity, isProjectile);
}

LL_TYPE_INSTANCE_HOOK(
    FireworkMobHurtHook,
    ll::memory::HookPriority::Normal,
    Mob,
    &Mob::$_hurt,
    ActorHurtResult,
    ActorDamageSource const& source,
    float                    damage,
    HurtParameters const&    params
) {
    if (source.mCause == SharedTypes::Legacy::ActorDamageCause::Fireworks
        && source.getEntityType() == ActorType::FireworksRocket && this->getEntityTypeId() != ActorType::Player) {
        auto*       rocket = this->getLevel().fetchEntity(source.getEntityUniqueID(), false);
        auto        it     = sFireworkShooters.find(rocket);
        auto const& uuid   = it != sFireworkShooters.end() ? it->second : mce::UUID::EMPTY();
        if (!hasPlayerDamagePermission(*this, uuid)) {
            return ActorHurtResult{ActorHurtResult::Type::NotHurt, std::nullopt, false};
        }
    }
    return origin(source, damage, params);
}

LL_TYPE_INSTANCE_HOOK(FireworkRemoveHook, ll::memory::HookPriority::Normal, Actor, &Actor::$remove, void) {
    if (this->getEntityTypeId() == ActorType::FireworksRocket) {
        sFireworkShooters.erase(this);
    }
    origin();
}

LAND_REGISTER_HOOK([](EventInterceptor& interceptor) {
    interceptor
        .registerHookIf<&HookConfig::FireworkDamageHook, FireworkInitHook, FireworkMobHurtHook, FireworkRemoveHook>(
            []() { sFireworkShooters.clear(); }
        );
});

} // namespace land::internal::interceptor
