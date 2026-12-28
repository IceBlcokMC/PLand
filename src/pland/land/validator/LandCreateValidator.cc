#include "LandCreateValidator.h"
#include "pland/PLand.h"
#include "pland/aabb/LandAABB.h"
#include "pland/land/Config.h"
#include "pland/land/Land.h"
#include "pland/land/LandHierarchy.h"
#include "pland/land/repo/LandRegistry.h"
#include "pland/land/validator/LandCreateError.h"

#include "ll/api/Expected.h"
#include "ll/api/service/Bedrock.h"

#include "mc/world/level/Level.h"
#include "mc/world/level/dimension/Dimension.h"
#include "mc/world/level/dimension/DimensionHeightRange.h"

#include <memory>

namespace land {

namespace {

ll::Expected<> validateCreateLandRange(LandRegistry& registry, std::shared_ptr<Land> const& land, bool checkLeaseOnly) {
    return LandCreateValidator::ensureLandRangeLegal(land->getAABB(), land->getDimensionId(), land->is3D())
        .and_then([&]() {
            return LandCreateValidator::ensureLandNotInForbiddenRange(land->getAABB(), land->getDimensionId());
        })
        .and_then([&]() { return LandCreateValidator::ensureLandRangeNoConflict(registry, land, std::nullopt); })
        .and_then([&]() -> ll::Expected<> {
            if (checkLeaseOnly && !land->isLeased()) {
                return LandCreateValidator::ensureLandNotInLeaseOnlyRange(land->getAABB(), land->getDimensionId());
            }
            return {};
        });
}

} // namespace

ll::Expected<> LandCreateValidator::validateCreateOrdinary(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    return validateCreateLandRange(registry, land, true);
}

ll::Expected<> LandCreateValidator::validateCreateLeased(LandRegistry& registry, std::shared_ptr<Land> const& land) {
    return validateCreateLandRange(registry, land, false);
}

ll::Expected<> LandCreateValidator::validateChangeRange(
    LandRegistry&                registry,
    std::shared_ptr<Land> const& land,
    LandAABB const&              newRange
) {
    return ensureLandRangeLegal(newRange, land->getDimensionId(), land->is3D())
        .and_then([&]() { return ensureLandNotInForbiddenRange(newRange, land->getDimensionId()); })
        .and_then([&]() { return ensureLandRangeNoConflict(registry, land, newRange); })
        .and_then([&]() -> ll::Expected<> {
            // 非租赁领地，确保新范围不在仅租赁范围内
            if (!land->isLeased()) {
                return ensureLandNotInLeaseOnlyRange(newRange, land->getDimensionId());
            }
            return {};
        });
}

ll::Expected<> LandCreateValidator::validateCreateSub(
    LandRegistry&                registry,
    std::shared_ptr<Land> const& parent,
    LandAABB const&              subRange
) {
    return ensureLandRangeLegal(subRange, parent->getDimensionId(), true).and_then([&]() {
        return ensureSubLandPositionLegal(registry, parent, subRange);
    });
}

ll::Expected<> LandCreateValidator::ensureLandNotInForbiddenRange(LandAABB const& range, LandDimid dimid) {
    auto const& conf = ConfigProvider::getConstraintsConfig();
    for (auto const& forbiddenRange : conf.forbiddenRanges) {
        if (forbiddenRange.dimensionId == dimid && LandAABB::isCollision(forbiddenRange.aabb, range)) {
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandInForbiddenRange,
                LandCreateError::RangePair{range, forbiddenRange.aabb}
            );
        }
    }
    return {};
}

ll::Expected<> LandCreateValidator::ensureLandNotInLeaseOnlyRange(LandAABB const& range, LandDimid dimid) {
    auto const& conf = ConfigProvider::getConstraintsConfig();
    for (auto const& leaseOnlyRange : conf.leaseOnlyRanges) {
        if (leaseOnlyRange.dimensionId == dimid && LandAABB::isCollision(leaseOnlyRange.aabb, range)) {
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandInLeaseOnlyRange,
                LandCreateError::RangePair{range, leaseOnlyRange.aabb}
            );
        }
    }
    return {};
}

ll::Expected<> LandCreateValidator::ensureLandRangeLegal(LandAABB const& range, LandDimid dimid, bool is3D) {
    auto const& conf = ConfigProvider::getConstraintsConfig().size;

    auto const length = range.getBlockCountX();
    auto const width  = range.getBlockCountZ();
    auto const height = range.getBlockCountY();

    auto dimension = ll::service::getLevel()->getDimension(dimid).lock();
    if (!dimension) {
        return ll::makeError<LandCreateError>(LandCreateErrorCode::DimensionUnavailable);
    }

    if (length < conf.minSideLength || width < conf.minSideLength) {
        return ll::makeError<LandCreateError>(
            LandCreateErrorCode::LandRangeTooSmall,
            LandCreateError::RangeLimit{conf.minSideLength}
        );
    }
    if (length > conf.maxSideLength || width > conf.maxSideLength) {
        return ll::makeError<LandCreateError>(
            LandCreateErrorCode::LandRangeTooLarge,
            LandCreateError::RangeLimit{conf.maxSideLength}
        );
    }

    if (is3D) {
        auto& dimHeightRange = dimension->mHeightRange;
        if (range.min.y < dimHeightRange->mMin) {
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandHeightOutOfDimensionRange,
                LandCreateError::HeightPair{range.min.y, dimHeightRange->mMin}
            );
        }
        if (range.max.y > dimHeightRange->mMax) {
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandHeightOutOfDimensionRange,
                LandCreateError::HeightPair{range.max.y, dimHeightRange->mMax}
            );
        }
        if (height < conf.minHeight) {
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandHeightTooSmall,
                LandCreateError::HeightPair{height, conf.minHeight}
            );
        }
    }

    return {};
}


ll::Expected<> LandCreateValidator::ensureLandRangeNoConflict(
    LandRegistry&                registry,
    std::shared_ptr<Land> const& land,
    std::optional<LandAABB>      newRange
) {
    auto& aabb = newRange ? *newRange : land->getAABB();

    auto const& conf = ConfigProvider::getConstraintsConfig().spacing;

    auto expanded = aabb.expanded(conf.minDistance, conf.includeY);
    auto lands    = registry.getLandAt(expanded.min.as(), expanded.max.as(), land->getDimensionId());
    if (lands.empty()) {
        return {};
    }

    for (auto& ld : lands) {
        if (newRange && ld == land) {
            continue; // 仅在更改范围时排除自己
        }

        if (LandAABB::isCollision(ld->getAABB(), aabb)) {
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandRangeConflict,
                LandCreateError::LandRef{ld->getName(), ld->getId()}
            );
        }
        if (!LandAABB::isComplisWithMinSpacing(ld->getAABB(), aabb, conf.minDistance)) {
            int actualDist = LandAABB::getMinSpacing(ld->getAABB(), aabb, conf.includeY);
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandSpacingTooSmall,
                LandCreateError::LandSpacing{
                    {ld->getName(), ld->getId()},
                    actualDist,
                    conf.minDistance
            }
            );
        }
    }
    return {};
}

ll::Expected<> LandCreateValidator::ensureSubLandPositionLegal(
    LandRegistry&                registry,
    std::shared_ptr<Land> const& parent,
    LandAABB const&              subRange
) {
    if (!LandAABB::isContain(parent->getAABB(), subRange)) {
        return ll::makeError<LandCreateError>(
            LandCreateErrorCode::SubLandNotInParent,
            LandCreateError::RangePair{subRange, parent->getAABB()}
        );
    }

    auto const& conf = ConfigProvider::getSubLandConfig();

    auto const minSpacing = conf.minSpacing;
    bool const includeY   = conf.minSpacingIncludeY;

    auto family  = LandHierarchy::getFamilyTree(registry, parent);
    auto parents = LandHierarchy::getSelfAndAncestors(registry, parent);

    // 子领地不能与家族内其他领地冲突
    for (auto& member : family) {
        if (member == parent) {
            continue; // 排除自身(因为 sub 是 parent 的子领地，所以 parent 必然与 sub 冲突)
        }
        if (parents.contains(member)) {
            continue; // 排除父领地(因为 sub 是 parent 的子领地，那么必然与整个家族内的父领地冲突)
        }

        auto& memberAABB = member->getAABB();

        if (LandAABB::isCollision(memberAABB, subRange)) {
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandRangeConflict,
                LandCreateError::LandRef{member->getName(), member->getId()}
            );
        }
        if (!LandAABB::isComplisWithMinSpacing(memberAABB, subRange, minSpacing, includeY)) {
            int actualDist = LandAABB::getMinSpacing(memberAABB, subRange, includeY);
            return ll::makeError<LandCreateError>(
                LandCreateErrorCode::LandSpacingTooSmall,
                LandCreateError::LandSpacing{
                    {member->getName(), member->getId()},
                    actualDist,
                    minSpacing
            }
            );
        }
    }
    return {};
}


} // namespace land
