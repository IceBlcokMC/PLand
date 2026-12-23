#pragma once
#include "pland/Global.h"

#include "ll/api/Expected.h"

namespace land::service {

class ServiceBootstrap;

/**
 * 服务生命周期接口。
 *
 * 三个钩子均为 protected，仅 ServiceBootstrap 可调用。
 */
class IService {
    friend class ServiceBootstrap;

public:
    virtual ~IService() = default;

    LD_DISABLE_COPY_AND_MOVE(IService);

protected:
    IService() = default;

    /// 初始化运行期资源。只能成功初始化一次，已初始化时重复调用返回错误。
    virtual ll::Expected<> init() = 0;

    /// 释放运行期资源。未初始化或重复调用均为无操作。
    virtual ll::Expected<> teardown() = 0;

    /// 按当前配置重建服务。未初始化时为无操作。
    virtual ll::Expected<> reload() = 0;
};

} // namespace land::service
