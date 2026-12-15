# 接口指南

PLand 的公开 C++ API 在头文件中以 `LDAPI` 宏标记（`__declspec(dllimport)`），标记 `LDAPI` / `LDNDAPI` 的成员均可调用。完整签名以对应版本的 SDK 头文件为准。

## 基本约定

- 头文件位于 include 路径的 `pland/` 目录下，例如 `#include "pland/PLand.h"`
- 公开 API 位于 `land` 命名空间，事件位于 `land::event`，服务位于 `land::service`
- `internal` 命名空间及目录下的内容为内部实现，不导出符号，不保证兼容性
- PLand 尚未进入 1.0.0，API 仍可能调整

::: tip 长期持有 Land
需要长期持有 `Land` 时，使用 `std::weak_ptr<Land>` 弱引用。
:::

## 核心类

| 类名                   | 命名空间        | 描述                                       |
| :--------------------- | :-------------- | :----------------------------------------- |
| `PLand`                | `land`          | 插件主入口（单例），提供各子系统的访问器   |
| `LandRegistry`         | `land`          | 领地注册表，领地存储与查询的核心           |
| `Land`                 | `land`          | 领地代理类，封装领地数据                   |
| `LandAABB` / `LandPos` | `land`          | 领地范围 / 坐标                            |
| `PriceCalculate`       | `land`          | 价格表达式解析与计算                       |
| `EconomySystem`        | `land`          | 经济系统，封装 EconomyBridge 双经济后端    |
| `SelectorManager`      | `land`          | 选区管理器，负责圈地与范围修改任务         |
| `DrawHandleManager`    | `land`          | 领地绘制管理，按玩家分配绘制句柄           |
| `ServiceLocator`       | `land::service` | 服务定位器，持有全部 Service               |

`PLand`、`SelectorManager`、`DrawHandleManager` 等资源均由插件主入口管理，通过 `PLand::getInstance()` 获取。

## 常用操作

以下示例中的函数仅作演示，实际按需组织到你的插件代码中。

### 查询领地

```cpp
#include "pland/PLand.h"
#include "pland/land/repo/LandRegistry.h"

void queryLand(mce::UUID const& playerUuid) {
    auto& registry = land::PLand::getInstance().getLandRegistry();

    // 按坐标查询（BlockPos + 维度 ID）
    auto land = registry.getLandAt(BlockPos{100, 64, 200}, 0);
    if (land) {
        // 找到了领地
    }

    // 按领地 ID 查询
    auto land2 = registry.getLand(123);

    // 查询某个玩家的所有领地
    auto lands = registry.getLands(playerUuid);

    // 判断某个玩家是否为领地操作员
    if (registry.isOperator(playerUuid)) { /* ... */ }
}
```

### 读取领地信息

```cpp
#include "pland/land/Land.h"

void readLand(std::shared_ptr<land::Land> const& land, mce::UUID const& playerUuid) {
    std::string name  = land->getName();        // 领地名
    auto        aabb  = land->getAABB();        // 领地范围
    auto        owner = land->getOwner();       // 主人 UUID
    auto        dimid = land->getDimensionId(); // 维度 ID
    bool        is3D  = land->is3D();           // 是否 3D 领地
    bool        isSub = land->isSubLand();      // 是否子领地

    // 玩家在此领地的有效角色（LandRole，冻结的领地统一视为 Actor）
    auto role = land->getEffectiveRole(playerUuid);
}
```

### 领地操作

创建、删除、转让、成员管理等操作通过 `LandManagementService` 完成，由它处理校验、价格、层级与事件的完整流程：

```cpp
#include "pland/PLand.h"
#include "pland/service/ServiceLocator.h"
#include "pland/service/LandManagementService.h"

void manageLand(Player& player, std::shared_ptr<land::Land> const& land, mce::UUID const& newOwner) {
    auto& mgmtService = land::PLand::getInstance().getServiceLocator().getLandManagementService();

    // 给领地添加成员（返回 ll::Expected，通过 has_value() 判断成功）
    auto result = mgmtService.addMember(player, land, newOwner);
    if (result.has_value()) {
        // 添加成功
    }

    // 转让领地
    mgmtService.transferLand(player, land, newOwner);
}
```

### 价格计算

```cpp
#include "pland/PLand.h"
#include "pland/aabb/LandAABB.h"
#include "pland/service/ServiceLocator.h"
#include "pland/service/LandPriceService.h"

void calcPrice() {
    auto& priceService = land::PLand::getInstance().getServiceLocator().getLandPriceService();

    // 计算一块领地的购买价格
    auto aabb  = land::LandAABB::make(LandPos{0, 0, 0}, LandPos{100, 64, 100});
    auto price = priceService.getOrdinaryLandPrice(aabb, 0, /* is3D */ true);
    if (price.has_value()) {
        int64_t original   = price->mOriginalPrice;   // 原价
        int64_t discounted = price->mDiscountedPrice; // 折扣后价格
    }
}
```

价格公式表达式见[领地配置文件](/user_guide/config.md#formula-价格表达式)。

### 经济系统

```cpp
#include "pland/economy/EconomySystem.h"

bool pay(mce::UUID const& playerUuid) {
    auto& economy = land::EconomySystem::getInstance();

    // 校验余额并扣款（返回 false 表示余额不足）
    return economy->reduce(playerUuid, 1000);
}
```

### 事件监听

事件系统使用 LeviLamina 的 `EventBus`，事件列表与监听方式见[事件定义](/developer_guide/cpp/events)。

## Service

v0.18 起，领地的高层操作由 Service 提供，全部通过 `PLand::getInstance().getServiceLocator()` 获取：

| Service                 | 作用                                 |
| :---------------------- | :----------------------------------- |
| `LandManagementService` | 领地管理（创建、删除、转让、成员等） |
| `LandHierarchyService`  | 子领地层级管理                       |
| `LandPriceService`      | 价格计算                             |
| `LeasingService`        | 租赁管理                             |
| `SelectionService`      | 选区任务管理                         |
