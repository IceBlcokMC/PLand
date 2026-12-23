#pragma once
#include "pland/Global.h"

#include "ll/api/Expected.h"

#include <memory>

namespace land {
class PLand;
}

namespace land::service {

class IService;
class LandService;

/**
 * 服务子系统初始化器，持有服务实例并管理其生命周期。
 */
class ServiceBootstrap {
    struct Impl;
    std::unique_ptr<Impl> impl;

public:
    explicit ServiceBootstrap(PLand& mod);
    ~ServiceBootstrap();

    LD_DISABLE_COPY_AND_MOVE(ServiceBootstrap);

    /// 按顺序启动全部服务。已初始化时返回错误，启动失败时按逆序回滚已启动的服务。
    LDNDAPI ll::Expected<> init();

    /// 按逆序释放全部服务。未初始化或重复调用均为无操作，单个服务失败不阻止其余服务清理。
    LDNDAPI ll::Expected<> teardown();

    /// 按顺序通知已启动的服务重载配置。未初始化时为无操作。
    LDNDAPI ll::Expected<> reload();

    LDNDAPI LandService& getLandService() const;
};

} // namespace land::service
