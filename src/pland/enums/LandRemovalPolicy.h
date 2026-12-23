#pragma once
#include <cstdint>

namespace land {

/**
 * 领地删除策略
 */
enum class LandRemovalPolicy : uint8_t {
    CurrentOnly,      // 只删当前（普通 or 子）
    Recursive,        // 递归删除子领地
    PromoteChildren,  // 删除当前，子领地提升
    TransferChildren, // 删除当前，子领地转移
};

} // namespace land
