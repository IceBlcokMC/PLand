#include "ServiceBootstrap.h"

#include "IService.h"
#include "LandService.h"
#include "pland/PLand.h"
#include "pland/land/repo/LandRegistry.h"
#include "pland/service/LandHierarchyService.h"
#include "pland/service/LandPriceService.h"

#include <string>
#include <vector>

namespace land::service {

struct ServiceBootstrap::Impl {
    PLand&                 mMod;
    LandHierarchyService   mHierarchy;
    LandPriceService       mPrice;
    LandService            mLandService;
    std::vector<IService*> mServices;
    bool                   mInitialized{false};

    explicit Impl(PLand& mod)
    : mMod(mod),
      mHierarchy(mod.getLandRegistry()),
      mPrice(mHierarchy),
      mLandService(mod, mHierarchy, mPrice),
      mServices{&mLandService} {}
};

ServiceBootstrap::ServiceBootstrap(PLand& mod) : impl(std::make_unique<Impl>(mod)) {}

ServiceBootstrap::~ServiceBootstrap() { (void)teardown(); }

ll::Expected<> ServiceBootstrap::init() {
    if (impl->mInitialized) {
        return ll::makeStringError("服务已初始化"_tr());
    }

    std::vector<IService*> started;
    for (auto* service : impl->mServices) {
        if (auto res = service->init(); !res) {
            for (auto it = started.rbegin(); it != started.rend(); ++it) {
                (void)(*it)->teardown();
            }
            return res;
        }
        started.push_back(service);
    }

    impl->mInitialized = true;
    return {};
}

ll::Expected<> ServiceBootstrap::teardown() {
    if (!impl->mInitialized) {
        return {};
    }

    std::string errorMessage;
    for (auto it = impl->mServices.rbegin(); it != impl->mServices.rend(); ++it) {
        if (auto res = (*it)->teardown(); !res) {
            if (!errorMessage.empty()) {
                errorMessage += "; ";
            }
            errorMessage += res.error().message();
        }
    }
    impl->mInitialized = false;
    if (!errorMessage.empty()) {
        return ll::makeStringError(errorMessage);
    }
    return {};
}

ll::Expected<> ServiceBootstrap::reload() {
    if (!impl->mInitialized) {
        return {};
    }
    for (auto* service : impl->mServices) {
        if (auto res = service->reload(); !res) {
            return res;
        }
    }
    return {};
}

LandService& ServiceBootstrap::getLandService() const { return impl->mLandService; }

} // namespace land::service
