#include "pland/land/Land.h"

#include "mc/platform/UUID.h"

#include "observer/ILandObserver.h"
#include "pland/Global.h"
#include "pland/PLand.h"
#include "pland/enums/LandOwnershipKind.h"
#include "pland/enums/LandRole.h"
#include "pland/land/Config.h"
#include "pland/utils/JsonUtil.h"
#include "repo/LandContext.h"


#include <unordered_set>
#include <vector>


namespace land {

namespace {

// 归属类型由领地主 UUID 派生，是本模块唯一的归属派生规则
LandOwnershipKind deriveOwnershipKind(mce::UUID const& uuid) {
    if (uuid == mce::UUID::EMPTY()) {
        return LandOwnershipKind::Ownerless;
    }
    if (uuid == SYSTEM_ACCOUNT_UUID) {
        return LandOwnershipKind::System;
    }
    return LandOwnershipKind::Player;
}

} // namespace

struct Land::Impl {
    LandContext          mContext;
    std::atomic_uint32_t mDirtyCounter;

    observer::ILandObserver* mObserver{nullptr};

    // cache
    mutable std::optional<mce::UUID>      mCacheOwner;
    mutable std::unordered_set<mce::UUID> mCacheMembers;
    mutable std::optional<int>            mCacheNestedLevel;
    mutable LandID                        mCacheRootLandId{INVALID_LAND_ID};

    void initCache() {
        mCacheOwner = std::nullopt;
        mCacheMembers.clear();

        if (mContext.ownershipKind != LandOwnershipKind::PendingMigration) {
            mCacheOwner = mce::UUID::fromString(mContext.owner);
        }
        mCacheMembers.reserve(mContext.members.size());
        for (auto const& member : mContext.members) {
            mCacheMembers.emplace(mce::UUID::fromString(member));
        }

        assertOwnershipConsistency();
    }

    /**
     * @brief 校验归属类型与领地主字段的一致性
     * @note 不一致时通过 logger.warn 输出，不修改数据
     */
    void assertOwnershipConsistency() const {
        auto& logger = PLand::getInstance().getSelf().getLogger();

        auto const cacheText = mCacheOwner ? mCacheOwner->asString() : std::string{"<none>"};
        auto const warn      = [&](std::string_view reason) {
            logger.warn(
                "Land {} ownership inconsistent ({}): kind={}, owner={}, cacheOwner={}",
                mContext.id,
                reason,
                static_cast<int>(mContext.ownershipKind),
                mContext.owner,
                cacheText
            );
        };

        switch (mContext.ownershipKind) {
        case LandOwnershipKind::Player:
            if (!mce::UUID::canParse(mContext.owner)) {
                warn("owner is not a parsable UUID");
            }
            break;
        case LandOwnershipKind::Ownerless:
            if (mContext.owner != mce::UUID::EMPTY().asString()) {
                warn("ownerless land still stores an owner");
            }
            break;
        case LandOwnershipKind::System:
            if (mContext.owner != SYSTEM_ACCOUNT_UUID_STR) {
                warn("system land owner is not the system account");
            }
            break;
        case LandOwnershipKind::PendingMigration:
            if (mce::UUID::canParse(mContext.owner)) {
                warn("owner is already a UUID");
            }
            break;
        }

        if (mContext.ownershipKind == LandOwnershipKind::PendingMigration) {
            if (mCacheOwner.has_value()) {
                warn("pending migration land has a cached owner");
            }
        } else if (!mCacheOwner.has_value()) {
            warn("owner cache is not initialized");
        }
    }
};

Land::Land() : impl(std::make_unique<Impl>()) {}
Land::Land(LandContext ctx) : Land{} {
    impl->mContext = std::move(ctx);
    impl->initCache();
}
Land::Land(LandAABB const& pos, LandDimid dimid, bool is3D, mce::UUID const& owner, LandPermTable ptable) : Land{} {
    impl->mContext.bounds        = pos;
    impl->mContext.dimensionId   = dimid;
    impl->mContext.is3D          = is3D;
    impl->mContext.owner         = owner.asString();
    impl->mContext.ownershipKind = deriveOwnershipKind(owner);
    impl->mContext.permissions   = ptable;

    impl->initCache();
}
Land::~Land() = default;

bool Land::isRegistered() const { return impl->mObserver != nullptr; }

LandAABB const& Land::getAABB() const { return impl->mContext.bounds; }

LandPos const& Land::getTeleportPos() const { return impl->mContext.teleportPoint; }
bool           Land::setTeleportPos(LandPos const& pos) {
    if (getAABB().hasPos(pos.as<>())) {
        impl->mContext.teleportPoint = pos;
        markDirty();
        return true;
    }
    return false;
}

LandID    Land::getId() const { return impl->mContext.id; }
LandDimid Land::getDimensionId() const { return impl->mContext.dimensionId; }

LandPermTable const& Land::getPermTable() const { return impl->mContext.permissions; }
void                 Land::setPermTable(LandPermTable permTable) {
    impl->mContext.permissions = permTable;
    markDirty();
}

mce::UUID const& Land::getOwner() const {
    if (!impl->mCacheOwner) {
        if (impl->mContext.ownershipKind == LandOwnershipKind::PendingMigration) {
            return mce::UUID::EMPTY();
        }
        impl->mCacheOwner = mce::UUID(impl->mContext.owner);
    }
    return *impl->mCacheOwner;
}
void Land::setOwner(mce::UUID const& uuid) {
    auto const kind = deriveOwnershipKind(uuid);
    auto const old  = impl->mCacheOwner.value_or(mce::UUID::EMPTY());

    if (old == uuid && kind == impl->mContext.ownershipKind) {
        return; // 归属状态未发生变化
    }

    auto const oldKind           = impl->mContext.ownershipKind;
    impl->mContext.previousOwner = impl->mContext.owner; // 记录上一任, 供审计与撤销使用
    impl->mCacheOwner            = uuid;
    impl->mContext.owner         = uuid.asString();
    impl->mContext.ownershipKind = kind;
    markDirty();
    impl->assertOwnershipConsistency();

    auto observer = tryGetObserver();
    if (!observer) {
        return;
    }
    if (old != uuid) {
        observer->onOwnerChanged(shared_from_this(), old, uuid);
    }
    if (oldKind != kind) {
        observer->onOwnershipChanged(shared_from_this(), oldKind, kind);
    }
}
LandOwnershipKind  Land::getOwnershipKind() const { return impl->mContext.ownershipKind; }
bool               Land::isOwnerless() const { return impl->mContext.ownershipKind == LandOwnershipKind::Ownerless; }
bool               Land::isPlayerOwned() const { return impl->mContext.ownershipKind == LandOwnershipKind::Player; }
std::string const& Land::getRawOwner() const { return impl->mContext.owner; }
std::optional<std::string> const& Land::getPreviousOwner() const { return impl->mContext.previousOwner; }
bool                              Land::isSystemOwned() const {
    assert(SYSTEM_ACCOUNT_UUID != mce::UUID::EMPTY());
    assert(SYSTEM_ACCOUNT_UUID.asString() == SYSTEM_ACCOUNT_UUID_STR);
    return impl->mContext.ownershipKind == LandOwnershipKind::System;
}
std::unordered_set<mce::UUID> const& Land::getMembers() const { return impl->mCacheMembers; }

bool Land::addLandMember(mce::UUID const& uuid) {
    if (isOwner(uuid) || isMember(uuid)) {
        return false;
    }
    impl->mCacheMembers.insert(uuid);
    impl->mContext.members.emplace_back(uuid.asString());
    markDirty();
    if (auto observer = tryGetObserver()) {
        observer->onMemberAdded(shared_from_this(), uuid);
    }
    return true;
}
bool Land::removeLandMember(mce::UUID const& uuid) {
    if (!isMember(uuid)) {
        return false;
    }
    impl->mCacheMembers.erase(uuid);
    std::erase_if(impl->mContext.members, [uuid = uuid.asString()](auto const& u) { return u == uuid; });
    markDirty();
    if (auto observer = tryGetObserver()) {
        observer->onMemberRemoved(shared_from_this(), uuid);
    }
    return true;
}
void Land::clearMembers() {
    impl->mCacheMembers.clear();
    impl->mContext.members.clear();
    markDirty();
    if (auto observer = tryGetObserver()) {
        observer->onMembersCleared(shared_from_this());
    }
}

std::string const& Land::getName() const { return impl->mContext.nickname; }
void               Land::setName(std::string const& name) {
    impl->mContext.nickname = name;
    markDirty();
}

int64_t Land::getLastOriginalPurchasePrice() const { return impl->mContext.lastOriginalPurchasePrice; }
void    Land::setLastOriginalPurchasePrice(int64_t price) {
    impl->mContext.lastOriginalPurchasePrice = price;
    markDirty();
}
int  Land::getOriginalBuyPrice() const { return static_cast<int>(getLastOriginalPurchasePrice()); }
void Land::setOriginalBuyPrice(int price) { setLastOriginalPurchasePrice(price); }

LandHoldType Land::getHoldType() const { return impl->mContext.holdType; }
LeaseState   Land::getLeaseState() const { return impl->mContext.leasingInfo.state; }
bool         Land::isBought() const { return impl->mContext.holdType == LandHoldType::Bought; }
bool         Land::isLeased() const { return impl->mContext.holdType == LandHoldType::Leased; }
bool   Land::isLeaseActive() const { return isLeased() && impl->mContext.leasingInfo.state == LeaseState::Active; }
bool   Land::isLeaseFrozen() const { return isLeased() && impl->mContext.leasingInfo.state == LeaseState::Frozen; }
bool   Land::isLeaseExpired() const { return isLeased() && impl->mContext.leasingInfo.state == LeaseState::Expired; }
time_t Land::getLeaseStartAt() const { return impl->mContext.leasingInfo.startAt; }
time_t Land::getLeaseEndAt() const { return impl->mContext.leasingInfo.endAt; }

void Land::setHoldType(LandHoldType type) {
    impl->mContext.holdType = type;
    markDirty();
}
void Land::setLeaseState(LeaseState state) {
    auto old = impl->mContext.leasingInfo.state;
    if (old != state) {
        impl->mContext.leasingInfo.state = state;
        markDirty();
        if (auto observer = tryGetObserver()) {
            observer->onLeaseStateChanged(shared_from_this(), old, state);
        }
    }
}
void Land::setLeaseStartAt(time_t ts) {
    impl->mContext.leasingInfo.startAt = ts;
    markDirty();
}
void Land::setLeaseEndAt(time_t ts) {
    impl->mContext.leasingInfo.endAt = ts;
    markDirty();
}

bool Land::is3D() const { return impl->mContext.is3D; }
bool Land::isOwner(mce::UUID const& uuid) const { return uuid != mce::UUID::EMPTY() && impl->mCacheOwner == uuid; }
bool Land::isMember(mce::UUID const& uuid) const { return impl->mCacheMembers.contains(uuid); }
bool Land::isFromThirdParty() const { return impl->mContext.fromThirdParty; }
bool Land::isConvertedLand() const { return isFromThirdParty(); }
bool Land::isOwnerDataIsXUID() const { return impl->mContext.ownershipKind == LandOwnershipKind::PendingMigration; }
bool Land::isDirty() const { return impl->mDirtyCounter.load(std::memory_order_relaxed) > 0; }
void Land::markDirty() {
    impl->mDirtyCounter.fetch_add(1, std::memory_order_relaxed);
    if (auto obs = tryGetObserver()) {
        obs->onMarkDirty(shared_from_this());
    }
}
void     Land::rollbackDirty() { impl->mDirtyCounter.fetch_sub(1, std::memory_order_relaxed); }
uint32_t Land::getDirtyCount() const { return impl->mDirtyCounter.load(std::memory_order_relaxed); }
void Land::resetDirtyCounter(uint32_t counter) const { impl->mDirtyCounter.store(counter, std::memory_order_relaxed); }

LandType Land::getType() const {
    if (isOrdinaryLand()) [[likely]] {
        return LandType::Ordinary;
    }
    if (isParentLand()) {
        return LandType::Parent;
    }
    if (isMixLand()) {
        return LandType::Mix;
    }
    if (isSubLand()) {
        return LandType::Sub;
    }
    [[unlikely]] throw std::runtime_error("Unknown land type");
}
bool Land::hasParentLand() const { return impl->mContext.parentLandId != INVALID_LAND_ID; }
bool Land::hasSubLand() const { return !impl->mContext.subLandIds.empty(); }

bool Land::isOrdinaryLand() const { return !hasParentLand() && !hasSubLand(); } // 无父 & 无子
bool Land::isParentLand() const { return !hasParentLand() && hasSubLand(); }    // 无父 & 有子
bool Land::isMixLand() const { return hasParentLand() && hasSubLand(); }        // 有父 & 有子
bool Land::isSubLand() const { return hasParentLand() && !hasSubLand(); }       // 有父 & 无子

bool Land::canCreateSubLand() const {
    if (isLeased()) return false;
    auto const& conf        = ConfigProvider::getSubLandConfig();
    auto        nestedLevel = getNestedLevel();
    return nestedLevel < conf.maxNestedDepth && nestedLevel < GlobalSubLandMaxNestedLevel
        && static_cast<int>(impl->mContext.subLandIds.size()) < conf.maxSubLandsPerLand;
}

LandID              Land::getParentLandID() const { return impl->mContext.parentLandId; }
LandID              Land::getRootLandID() const { return impl->mCacheRootLandId; }
std::vector<LandID> Land::getSubLandIDs() const { return impl->mContext.subLandIds; }

int Land::getNestedLevel() const { return impl->mCacheNestedLevel.value_or(ROOT_LAND_NESTED_LEVEL); }


bool Land::isCollision(BlockPos const& pos, int radius) const {
    LandPos minPos(pos.x - radius, impl->mContext.is3D ? pos.y - radius : impl->mContext.bounds.min.y, pos.z - radius);
    LandPos maxPos(pos.x + radius, impl->mContext.is3D ? pos.y + radius : impl->mContext.bounds.max.y, pos.z + radius);
    auto    aabb = LandAABB(minPos, maxPos);
    return isCollision(aabb);
}

bool Land::isCollision(LandAABB const& aabb) const { return LandAABB::isCollision(impl->mContext.bounds, aabb); }


LandPermType Land::getPermType(mce::UUID const& uuid) const { return getEffectiveRole(uuid); }
LandRole     Land::getEffectiveRole(mce::UUID const& uuid) const {
    if (isOwnerless() || isLeaseFrozen()) {
        return LandRole::Actor;
    }
    if (isOwner(uuid)) return LandRole::Owner;
    if (isMember(uuid)) return LandRole::Member;
    return LandRole::Actor;
}

void Land::migrateOwner(mce::UUID const& ownerUUID) {
    if (isFromThirdParty() && isOwnerDataIsXUID()) {
        setOwner(ownerUUID);
    }
}

void Land::load(nlohmann::json& json) {
    json_util::merge_versioned_and_deserialize(json, impl->mContext, true);
    impl->initCache();
}
nlohmann::json Land::toJson() const { return json_util::struct_to_json(impl->mContext); }

bool Land::operator==(Land const& other) const { return impl->mContext.id == other.impl->mContext.id; }


// friend API
LandContext& Land::_getContext() const { return impl->mContext; }
void         Land::_setCachedNestedLevel(int level) { impl->mCacheNestedLevel = level; }
void         Land::_setLandId(LandID id) { impl->mContext.id = id; }
void         Land::_setCachedRootLandID(LandID id) { impl->mCacheRootLandId = id; }
void         Land::_reinit(LandContext context, unsigned int dirtyDiff) {
    impl->mContext = std::move(context);
    resetDirtyCounter(dirtyDiff);
    impl->initCache();
}
bool Land::_setAABB(LandAABB const& newRange) {
    if (!isOrdinaryLand()) {
        return false;
    }
    impl->mContext.bounds = newRange;
    markDirty();
    return true;
}

observer::ILandObserver* Land::tryGetObserver() const { return impl->mObserver; }
void                     Land::setObserver(observer::ILandObserver* observer) {
    // nullptr 表示解除观察 (领地从注册表移除后调用, 防止删除后的修改被"幽灵写回")
    impl->mObserver = observer;
}

} // namespace land
