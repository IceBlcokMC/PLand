# Bridge 指南

Bridge 是 `@runtime` 模块提供的跨脚本通信机制：一方导出函数或对象，另一方按标识符导入调用，调用由 PLand 的 C++ 层在两个引擎之间转发。

## 导出

`bridge.exports(标识符, 函数或对象)`：

```js
import { bridge } from "@runtime";
import { landRegistry } from "@pland";

// 导出函数
bridge.exports("myaddon:calcTax", (price, rate) => price * rate);

// 导出对象或类实例（仅支持方法调用）
class Counter {
  count = 0;

  add(n) {
    this.count += n;
    return this.count;
  }
}
bridge.exports("myaddon:counter", new Counter());

// 导出普通对象
bridge.exports("myaddon:service", {
  getInfo(landId) {
    const land = landRegistry.getLandById(landId);
    return land ? { id: land.id, name: land.getName() } : null;
  },
});
```

标识符必须非空，格式约定为 `命名空间:名称`（如 `myaddon:calcTax`），全局唯一，重复导出会抛出异常。可导出的目标仅限函数、普通对象和类实例；数组、`Promise` 与 `Proxy` 不支持跨引擎访问，导出时会抛出异常。

撤销导出用 `bridge.unexport(标识符)`，返回是否撤销成功。只能撤销当前脚本自己导出的内容，标识符不存在或不属于当前脚本时返回 `false`；可在 `onDisable` 中清理。

## 导入与调用

`bridge.imports(标识符)` 返回导入结果，目标不存在时返回 `null`。导出函数返回可直接调用的包装函数；导出对象返回代理对象，通过属性访问方法，属性不存在或不是函数时会抛出异常。调用由 C++ 层转发到目标脚本执行：

```js
import { bridge } from "@runtime";

const calcTax = bridge.imports("myaddon:calcTax");
if (calcTax) {
  const tax = calcTax(100, 0.1);
}

const counter = bridge.imports("myaddon:counter");
counter.add(1); // 1
```

也可以用 `bridge.has(标识符)` 先判断导出是否存在。

## 序列化

跨脚本调用的参数和返回值都经过 structured clone，双方拿到的都是副本，修改副本不影响另一方。

可传递的类型：`undefined`、`null`、`boolean`、`number`、`string`、`bigint`、`object`、`Array`、`Date`、`RegExp`、`Map`、`Set`。

:::warning 函数与类实例不可传递
函数、类实例等带引用的对象不能作为参数或返回值跨脚本传递；参数无法序列化时调用直接抛出异常。
:::

## 错误处理

目标脚本抛出的异常会在目标侧记录日志，调用方收到的是统一的 `Error`（消息为 `An exception occurred while the bridge was calling the remote`），不包含原始异常信息。

## 生命周期

导入的函数和对象都提供 `$isDestroyed()`，目标已被撤销导出或目标脚本已卸载时返回 `true`。

:::warning 目标脚本卸载后代理失效
目标脚本卸载或热重载后，之前导入的代理失效，调用会抛出 `ReferenceError`。恢复方式：调用前用 `has()` 或 `$isDestroyed()` 判断，捕获异常后重新 `imports()` 获取新代理。
:::

:::tip 加载顺序
依赖其它脚本的导出时，应在对方导出完成后再 `imports()`；`manifest.json` 的 `dependencies` 可以保证加载顺序。
:::

## 完整示例

仓库中的 [test-bridge-provider](https://github.com/IceBlcokMC/PLand/blob/main/tests/test-bridge-provider/index.js) 与 [test-bridge-consumer](https://github.com/IceBlcokMC/PLand/blob/main/tests/test-bridge-consumer/index.js) 是一对可运行的跨引擎示例：前者导出函数与对象，后者导入并验证调用、序列化、错误处理与撤销导出流程。
