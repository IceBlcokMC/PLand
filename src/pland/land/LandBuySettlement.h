#pragma once
#include <cstdint>

#include <mc/platform/UUID.h>

namespace land {

struct LandBuySettlement {
    mce::UUID payerUuid; // 付款玩家 UUID（不是操作玩家）
    int64_t   amount{0}; // 应付金额（折后价；经济系统关闭时为 0）
};

} // namespace land
