# Bridge 指南

Bridge 是 `@runtime` 模块提供的跨脚本通信机制：一方导出函数或对象，另一方按标识符导入调用，调用由 PLand 的 C++ 层在两个引擎之间转发。

## 导出

`bridge.exports(标识符, 函数或对象)`：

```js
import { bridge } from "@runtime";
import { landRegistry } from "@pland";

// 导出函数
bridge.exports("myaddon:calcTax", (price, rate) => price * rate);

// 导出对象（类实例只支持方法调用）
bridge.exports("myaddon:service", {
  getInfo(landId) {
    const land = landRegistry.getLandById(landId);
    return land ? { id: land.id, name: land.getName() } : null;
  },
});
```

:::warning 标识符全局唯一
标识符格式为 `命名空间:名称`（如 `myaddon:calcTax`），重复导出会抛出异常。撤销导出用 `bridge.unexport(标识符)`，只能撤销当前脚本自己导出的内容，可在 `onDisable` 中清理。
:::

## 导入与调用

`bridge.imports(标识符)` 返回代理对象，目标不存在时返回 `null`。导入后的函数和对象与本地用法一致，实际调用由 C++ 层转发到目标脚本执行：

```js
import { bridge } from "@runtime";

const calcTax = bridge.imports("myaddon:calcTax");
if (!calcTax) {
  // 目标脚本未加载、尚未执行到导出、或已卸载
}

const tax = calcTax(100, 0.1);
```

也可以用 `bridge.has(标识符)` 先判断导出是否存在。

## 序列化

跨脚本调用的参数和返回值都经过 structured clone，双方拿到的都是副本。

可传递的类型：`undefined`、`null`、`boolean`、`number`、`string`、`bigint`、`object`、`Array`、`Date`、`RegExp`、`Map`、`Set`。

:::warning 函数与类实例不可传递
函数、类实例等带引用的对象不能作为参数或返回值跨脚本传递。
:::

## 生命周期

:::warning 目标脚本卸载后代理失效
目标脚本卸载或热重载后，之前导入的代理失效，调用会抛出 `ReferenceError`。恢复方式：调用前用 `has()` 检查，或通过导入对象的 `$isDestroyed()` 判断目标是否已失效，捕获异常后重新 `imports()` 获取新代理。
:::

:::tip 加载顺序
依赖其它脚本的导出时，应在对方导出完成后再 `imports()`；`manifest.json` 的 `dependencies` 可以保证加载顺序。
:::
