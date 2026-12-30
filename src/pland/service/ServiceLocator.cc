#include "ServiceLocator.h"

#include "LandManagementService.h"
#include "LandPriceService.h"
#include "LeasingService.h"
#include "pland/PLand.h"

#include <memory>

namespace land {
namespace service {

struct ServiceLocator::Impl {
    std::unique_ptr<LandPriceService>      mLandPriceService{nullptr};
    std::unique_ptr<LandManagementService> mLandManagementService{nullptr};
    std::unique_ptr<LeasingService>        mLeasingService{nullptr};

    void init(PLand& entry) {
        mLandPriceService      = std::make_unique<LandPriceService>(entry.getLandRegistry());
        mLandManagementService = std::make_unique<LandManagementService>(
            entry.getLandRegistry(),
            *entry.getSelectorManager(),
            *mLandPriceService
        );
        mLeasingService = std::make_unique<LeasingService>(entry.getLandRegistry(), *mLandPriceService);
    }
    void destroy() {
        mLeasingService.reset();
        mLandManagementService.reset();
        mLandPriceService.reset();
    }
};

ServiceLocator::ServiceLocator(PLand& entry) : impl(std::make_unique<Impl>()) { impl->init(entry); }
ServiceLocator::~ServiceLocator() { impl->destroy(); }

LandManagementService& ServiceLocator::getLandManagementService() const { return *impl->mLandManagementService; }
LandPriceService&      ServiceLocator::getLandPriceService() const { return *impl->mLandPriceService; }
LeasingService&        ServiceLocator::getLeasingService() const { return *impl->mLeasingService; }

} // namespace service
} // namespace land
