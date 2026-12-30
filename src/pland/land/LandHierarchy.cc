#include "LandHierarchy.h"

#include "pland/land/Land.h"
#include "pland/land/policy/LandPolicy.h"
#include "pland/land/repo/LandRegistry.h"
#include "pland/land/repo/TransactionContext.h"

#include <stack>

namespace land {

ll::Expected<> LandHierarchy::attachSubLand(
    LandRegistry&                registry,
    std::shared_ptr<Land> const& parent,
    std::shared_ptr<Land> const& sub
) {
    if (auto expected = LandPolicy::validateSubLandRelation(parent, sub); !expected) {
        return expected;
    }
    auto result = registry.executeTransaction({parent, sub}, [&](TransactionContext& ctx) -> bool {
        if (sub->getId() == INVALID_LAND_ID) {
            ctx.allocateId(sub); // 分配ID
        }
        parent->_getContext().subLandIds.push_back(sub->getId());
        sub->_getContext().parentLandId = parent->getId();

        parent->markDirty();
        sub->markDirty();
        return true;
    });
    if (result) {
        // parent 可能位于任意层级，但parent下新建的 sub 领地，这个新领地没有子节点，直接进行 +1
        sub->_setCachedNestedLevel(parent->getNestedLevel() + 1);

        // 如果父领地无上级领地（根），按照约定，自己就是根节点
        // [...任意层级的领地/根] -> parent-> sub
        //         ^                  |      |
        //         |--<<--<<--<<--<<--|-<<-<-|
        if (!parent->hasParentLand()) {
            parent->_setCachedRootLandID(parent->getId());
        }
        // 父领地已有上级（已设置），同一个子树, 根不变，直接继承
        sub->_setCachedRootLandID(parent->getRootLandID());
    }
    return result;
}

ll::Expected<> LandHierarchy::deleteSubLand(LandRegistry& registry, std::shared_ptr<Land> const& sub) {
    if (auto expected = LandPolicy::validateBoughtLand(sub); !expected) {
        return expected;
    }
    if (!sub->isSubLand()) {
        return ll::makeStringError("The land type does not match the required type");
    }

    auto parent = getParentLand(registry, sub);
    if (!parent) {
        return ll::makeStringError("The parent land is null");
    }

    // isSubLand 约束 sub 必须为最底层，那么 sub 后面没有任何节点，这里不需要更新层级缓存
    auto result = registry.executeTransaction({parent, sub}, [&](TransactionContext& context) -> bool {
        std::erase_if(parent->_getContext().subLandIds, [&](LandID id) { return id == sub->getId(); });
        parent->markDirty();
        context.markForRemoval(sub);
        return true;
    });
    return result;
}

ll::Expected<> LandHierarchy::deleteLandRecursive(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    if (auto expected = LandPolicy::validateBoughtLand(land); !expected) {
        return expected;
    }
    if (!land->isParentLand() && !land->isMixLand()) {
        return ll::makeStringError("The land type does not match the required type");
    }
    std::unordered_set<std::shared_ptr<Land>> txnParticipants; // 事务参与者

    std::shared_ptr<Land> parent{nullptr}; // 当前领地的父节点
    if (land->hasParentLand()) {
        parent = getParentLand(registry, land);
        txnParticipants.insert(parent);
    }

    auto removalTargets = getSelfAndDescendants(registry, land);
    txnParticipants.insert(removalTargets.begin(), removalTargets.end());

    auto result = registry.executeTransaction(txnParticipants, [&](TransactionContext& context) -> bool {
        // 擦除父领地中的记录
        if (parent) {
            std::erase_if(parent->_getContext().subLandIds, [&](LandID const& id) { return id == land->getId(); });
            parent->markDirty();
        }
        // 联级移除子领地
        for (auto tar : removalTargets) {
            assert(tar != parent); // 父领地不应该被移除
            context.markForRemoval(tar);
        }
        return true;
    });
    return result;
}

ll::Expected<>
LandHierarchy::deleteParentLandAndPromoteChildren(LandRegistry& registry, std::shared_ptr<Land> const& parent) {
    if (auto expected = LandPolicy::validateBoughtLand(parent); !expected) {
        return expected;
    }
    if (!parent->isParentLand()) {
        return ll::makeStringError("The land type does not match the required type");
    }
    std::unordered_set<std::shared_ptr<Land>> txnParticipants; // 事务参与者

    auto subs = getSubLands(registry, parent);

    txnParticipants.insert(parent);
    txnParticipants.insert(subs.begin(), subs.end());

    auto result = registry.executeTransaction(txnParticipants, [&](TransactionContext& context) -> bool {
        for (auto& sub : subs) {
            sub->_getContext().parentLandId = INVALID_LAND_ID;
            sub->markDirty();
        }
        context.markForRemoval(parent);
        return true;
    });
    if (result) {
        // 因 parent 是根节点，其 getNestedLevel 为 0
        // 而 parent 名下的子领地的层级为1，现在进行了提权，整个树 subs[i] 需要进行 -1 操作
        auto top = parent->getNestedLevel();
        for (auto& sub : subs) {
            updateNestedLevels(registry, sub, top);
        }
    }
    return result;
}

ll::Expected<>
LandHierarchy::deleteMixLandAndTransferChildren(LandRegistry& registry, std::shared_ptr<Land> const& mixLand) {
    if (auto expected = LandPolicy::validateBoughtLand(mixLand); !expected) {
        return expected;
    }
    if (!mixLand->isMixLand()) {
        return ll::makeStringError("The land type does not match the required type");
    }
    std::unordered_set<std::shared_ptr<Land>> txnParticipants; // 事务参与者

    auto parent = getParentLand(registry, mixLand);
    auto subs   = getSubLands(registry, mixLand);

    assert(parent != nullptr); // mixLand 必须有父节点

    txnParticipants.insert(parent);
    txnParticipants.insert(mixLand);
    txnParticipants.insert(subs.begin(), subs.end());

    auto result = registry.executeTransaction(txnParticipants, [&](TransactionContext& context) -> bool {
        std::erase_if(parent->_getContext().subLandIds, [&](LandID const& id) { return id == mixLand->getId(); });
        context.markForRemoval(mixLand); // 移除 mixLand
        parent->markDirty();

        auto const parentId = parent->getId();
        for (auto& sub : subs) {
            sub->_getContext().parentLandId = parentId;
            parent->_getContext().subLandIds.push_back(sub->getId()); // 添加子领地到父领地记录中
            sub->markDirty();
            parent->markDirty();
        }
        return true;
    });
    if (result) {
        // mixLand 是混合领地，在树中间，层级为 parent + 1
        // 现在 mixLand 被移除，其子领地层级为 minLand + 1，需要 -1 操作
        auto mix = mixLand->getNestedLevel();
        for (auto& sub : subs) {
            updateNestedLevels(registry, sub, mix);
        }
    }
    return result;
}

std::shared_ptr<Land> LandHierarchy::getParentLand(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    if (land->isParentLand() || !land->hasParentLand()) {
        return nullptr;
    }
    return registry.getLand(land->getParentLandID());
}

std::vector<std::shared_ptr<Land>>
LandHierarchy::getSubLands(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    if (!land->hasSubLand()) {
        return {};
    }
    return registry.getLands(land->getSubLandIDs());
}

int LandHierarchy::getNestedLevel(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    if (!land->hasParentLand()) {
        return ROOT_LAND_NESTED_LEVEL;
    }
    // 缓存命中就不用沿 parent 链往上爬，缓存没值时再走遍历
    if (int cached = land->getNestedLevel(); cached > 0) {
        return cached;
    }

    std::stack<std::shared_ptr<Land>> stack;
    stack.push(getParentLand(registry, land));
    int level = ROOT_LAND_NESTED_LEVEL;
    while (!stack.empty()) {
        auto curr = stack.top();
        stack.pop();
        level++;
        if (curr->hasParentLand()) {
            stack.push(getParentLand(registry, curr));
        }
    }
    return level;
}

void LandHierarchy::updateNestedLevels(LandRegistry& registry, std::shared_ptr<Land> const& root, int rootLevel) {
    // 整棵子树的根缓存都指向同一个根领地
    // root 自己可能还有父领地（子树移交后的场景），先向上找到真正的根
    LandID subtreeRootId = root->getId();
    if (root->hasParentLand()) {
        if (root->hasRootLandID()) {
            subtreeRootId = root->getRootLandID();
        } else {
            auto rootLand = getRootLand(registry, root);
            subtreeRootId = rootLand ? rootLand->getId() : root->getId();
        }
    }

    std::stack<std::pair<std::shared_ptr<Land>, int>> stack;
    stack.push({root, rootLevel});

    while (!stack.empty()) {
        auto [curr, level] = stack.top();
        stack.pop();

        curr->_setCachedNestedLevel(level);
        if (curr == root && !root->hasParentLand() && !root->hasSubLand()) {
            // 整棵树只有一个普通领地，缓存保持无效
            curr->_setCachedRootLandID(INVALID_LAND_ID);
        } else {
            curr->_setCachedRootLandID(subtreeRootId);
        }

        if (curr->hasSubLand()) {
            for (auto& child : getSubLands(registry, curr)) {
                stack.push({child, level + 1});
            }
        }
    }
}
std::shared_ptr<Land> LandHierarchy::getRootLand(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    if (!land->hasParentLand()) {
        return land;
    }
    // 缓存命中就不用沿 parent 链往上爬，缓存没值时再走遍历
    if (land->hasRootLandID()) {
        if (auto root = registry.getLand(land->getRootLandID())) {
            return root;
        }
    }
    std::shared_ptr<Land> cur = land;
    while (auto parent = getParentLand(registry, cur)) {
        cur = parent;
    }
    return cur;
}

std::unordered_set<std::shared_ptr<Land>>
LandHierarchy::getFamilyTree(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    auto root = getRootLand(registry, land);
    return getSelfAndDescendants(registry, root);
}

ll::coro::Generator<std::shared_ptr<Land>>
LandHierarchy::iterateDescendants(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    std::stack<std::shared_ptr<Land>> stack;
    stack.push(land);
    while (!stack.empty()) {
        auto current = stack.top();
        stack.pop();
        co_yield current;
        if (current->hasSubLand()) {
            for (auto& ptr : getSubLands(registry, current)) {
                stack.push(ptr);
            }
        }
    }
}

ll::coro::Generator<std::shared_ptr<Land>>
LandHierarchy::iterateAncestors(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    std::stack<std::shared_ptr<Land>> stack;
    stack.push(land);
    while (!stack.empty()) {
        auto cur = stack.top();
        stack.pop();
        co_yield cur;
        if (cur->hasParentLand()) {
            stack.push(getParentLand(registry, cur));
        }
    }
}

std::unordered_set<std::shared_ptr<Land>>
LandHierarchy::getSelfAndAncestors(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    std::unordered_set<std::shared_ptr<Land>> parentLands;
    for (auto ptr : iterateAncestors(registry, land)) {
        parentLands.insert(ptr);
    }
    return parentLands;
}

std::unordered_set<std::shared_ptr<Land>>
LandHierarchy::getSelfAndDescendants(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    std::unordered_set<std::shared_ptr<Land>> descendants;
    for (auto ptr : iterateDescendants(registry, land)) {
        descendants.insert(ptr);
    }
    return descendants;
}

} // namespace land
