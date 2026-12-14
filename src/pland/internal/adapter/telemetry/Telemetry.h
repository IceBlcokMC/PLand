#pragma once
#include "ll-bstats/Telemetry.h"

#include <atomic>

namespace land::internal::adapter {

class Telemetry : public ll_bstats::Telemetry {
    std::atomic_bool mNeedUpdateConfigData{false}; // true: 重新从配置文件拉取新的数据

public:
    Telemetry();

    void initCharts() override;

    void collect() override;

    inline void onConfigUpdated() { mNeedUpdateConfigData.store(true, std::memory_order_release); }
};

} // namespace land::internal::adapter
