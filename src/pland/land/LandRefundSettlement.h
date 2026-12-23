#pragma once
#include <cstdint>

#include <mc/platform/UUID.h>

namespace land {

struct LandRefundSettlement {
    mce::UUID recipient; // 收款玩家
    int64_t   amount{0}; // 退款金额
};

} // namespace land
