#include "HookRegistry.h"
#include "pland/internal/interceptor/EventInterceptor.h"
#include "pland/internal/interceptor/InterceptorConfig.h"
#include "pland/internal/interceptor/helper/InterceptorHelper.h"

#include "ll/api/base/ScopedValue.h"
#include "ll/api/memory/Hook.h"

#include "mc/entity/components/ActorOwnerComponent.h"
#include "mc/entity/components/InsideBlockWithPosAndBlockComponent.h"
#include "mc/entity/components/PowderSnowBlockFlag.h"
#include "mc/world/actor/player/Player.h"
#include "mc/world/level/BlockSource.h"
#include "mc/world/level/block/CauldronBlock.h"

#include <utility>

namespace land::internal::interceptor {

// https://github.com/IceBlcokMC/PLand/issues/70
// BDS 26.60：在 ECS 回调中记录触发者，只拦截方块消耗，保留原版灭火逻辑。
namespace {

using SnowContacts = InsideBlockWithPosAndBlockComponent<PowderSnowBlockFlag>;

thread_local Actor* tSnowActor     = nullptr;
thread_local Actor* tCauldronActor = nullptr;

bool canConsume(Actor* actor, BlockSource& region, BlockPos const& pos) {
    if (!actor || !actor->isPlayer()) return true;

    auto land = PLand::getInstance().getLandRegistry().getLandAt(pos, region.getDimensionId());
    return hasRolePermission<&RolePerms::allowExtinguishPowderSnow>(land, static_cast<Player&>(*actor).getUuid());
}

} // namespace

using namespace ll::memory_literals;

// createServerSideClearFireSystem 的 tick 和 singleTick 共用此回调。
// LL 未展开接触列表的布局，直接传回原函数，由它逐格调用 clearFire。
//(MCNAPI，暂时先用特征码,以下同理)
LL_STATIC_HOOK(
    PowderSnowTickHook,
    ll::memory::HookPriority::Normal,
    "41 57 41 56 56 57 53 48 83 EC 20 48 8B 3A 80 BF ?? ?? ?? ?? 00 0F 85 ?? ?? ?? "
    "?? 48 89 CE 48 8B 8F ?? ?? ?? ?? 4C 8B B7"_sig,
    void,
    SnowContacts const&        contacts,
    ActorOwnerComponent const& owner
) {
    ll::ScopedValue scope{tSnowActor, owner.mActor.get()};
    origin(contacts, owner);
}

// PowderSnowBlock::clearFire
LL_STATIC_HOOK(
    PowderSnowClearFireHook,
    ll::memory::HookPriority::Normal,
    "41 57 41 56 41 54 56 57 53 48 81 EC 88 00 00 00 4C 89 C3 48 89 D6 48 89 CF 48 "
    "8B 05 ?? ?? ?? ?? 48 31 E0 48 89 84 24 80 00 00 00 48 8B 01 48 8B 80 58 01 00 00"_sig,
    void,
    BlockSource&    region,
    BlockPos const& pos,
    Block const&    block
) {
    if (canConsume(tSnowActor, region, pos)) {
        origin(region, pos, block);
    }
}

// ServerStandInCauldronSystem::SystemImpl::_checkInsideCauldron
LL_STATIC_HOOK(
    CheckInsideCauldronHook,
    ll::memory::HookPriority::Normal,
    "55 41 57 41 56 41 54 56 57 53 48 81 EC F0 00 00 00 48 8D AC 24 80 00 00 00 44 "
    "0F 29 45 60 0F 29 7D 50 0F 29 75 40 48 C7 45 38 FE FF FF FF 48 8B 31 80 BE"_sig,
    void,
    ActorOwnerComponent& owner
) {
    ll::ScopedValue scope{tCauldronActor, owner.mActor.get()};
    origin(owner);
}

// CauldronBlock::setLiquidLevel
LL_TYPE_INSTANCE_HOOK(
    CauldronClearFireHook,
    ll::memory::HookPriority::Normal,
    CauldronBlock,
    "55 41 57 41 56 41 54 56 57 53 48 83 EC 70 48 8D 6C 24 70 48 C7 45 F8 FE FF FF FF "
    "44 89 CB 4C 89 C6 48 89 D7 48 8B 02 48 8B 40 10 48 89 D1 4C 89 C2"_sig,
    void,
    BlockSource&       region,
    BlockPos const&    pos,
    int                liquidLevel,
    CauldronLiquidType type
) {
    auto* actor = std::exchange(tCauldronActor, nullptr);
    if (canConsume(actor, region, pos)) {
        origin(region, pos, liquidLevel, type);
    }
}

LAND_REGISTER_HOOK([](EventInterceptor& interceptor) {
    interceptor.registerHookIf<&HookConfig::PowderSnowClearFireHook, PowderSnowTickHook, PowderSnowClearFireHook>();
    interceptor.registerHookIf<&HookConfig::CauldronClearFireHook, CheckInsideCauldronHook, CauldronClearFireHook>();
});

} // namespace land::internal::interceptor
