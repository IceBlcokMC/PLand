# 事件系统指南

内置脚本通过 `@levilamina` 模块的 `eventBus` 监听、取消和发布事件。事件类型的完整定义见 PLand 仓库的 [`EventSystem.d.ts`](https://github.com/IceBlcokMC/PLand/blob/main/src-scripts/types/EventSystem.d.ts)，本篇只讲用法。

## 监听事件

`subscribe(事件名, 回调, 优先级?)` 返回监听器 ID，不再需要时传给 `unsubscribe` 退订。优先级从 `Highest` 到 `Lowest`，越高越先触发，默认 `Normal`：

```js
import { eventBus, EventPriority } from "@levilamina";

const id = eventBus.subscribe(
  "PlayerEnterLandEvent",
  (ev) => {
    // 处理事件
  },
  EventPriority.High,
);

eventBus.unsubscribe(id);
```

:::warning 事件对象仅在当前回调内有效
把事件对象保存到回调外访问会抛出异常，要保留数据就在回调内取出字段。
:::

:::tip land 与 landId
大多数领地事件带 `land` 属性（领地对象）；少数高频事件只带 `landId`，需要领地对象时用 `LandRegistry.getLandById(landId)` 获取。
:::

## 取消事件

可取消事件实现了取消接口：读 `ev.isCancelled`，调 `ev.cancel()`（或 `ev.setCancelled(true)`）阻止本次操作：

```js
// 阻止删除仍有子领地的领地
eventBus.subscribe("PlayerDeleteLandBeforeEvent", (ev) => {
  if (ev.land.getSubLandIDs().length > 0) {
    ev.cancel();
  }
});
```

可取消的事件类在类型定义中实现了 `CancellableMixin` 接口。

:::tip 非只读字段可以直接赋值
类型定义中不带 `readonly` 的字段可以直接赋值，赋值后操作以新值生效：

```js
// 买地价格翻倍
eventBus.subscribe("PlayerBuyLandBeforeEvent", (ev) => {
  ev.payMoney = ev.payMoney * 2n; // bigint 运算
});
```
:::

## 发布事件

`eventBus.emit(event)` 向所有脚本广播事件，`eventBus.emitTo(event, pluginName)` 只发给指定脚本。

:::warning 并非所有事件都能由脚本构造
只有类型定义中构造函数不带 `private` 的事件类可以 `new` 出来发布：

```js
import { eventBus } from "@levilamina";
import { LandRefundFailedEvent, ScriptEvent } from "@pland";

// 脚本间通信事件，见下一节
eventBus.emit(new ScriptEvent("myaddon:levelup", { level: 3 }));

// 退款失败通知
eventBus.emit(new LandRefundFailedEvent(land, playerUuid, 100n));
```
:::

## 脚本间通信（ScriptEvent）

`ScriptEvent` 是脚本间通信的专用事件，用 `type` 字符串区分具体事件，建议用 `命名空间:事件名` 的格式命名避免冲突：

```js
// 发布方
eventBus.emit(new ScriptEvent("myaddon:levelup", { level: 3 }));

// 监听方：所有脚本事件都以 ScriptEvent 到达，先按 type 过滤
eventBus.subscribe("ScriptEvent", (ev) => {
  if (ev.type !== "myaddon:levelup") return;

  ev.pluginName; // 发布方脚本名
  ev.data.level; // 3
});
```

:::warning data 是副本，且可能为 null
`data` 通过 structured clone 传递，监听方拿到的是副本，且每次访问 `data` 都会生成新副本。发布方脚本卸载或重载后，监听方访问 `data` 得到 `null`。
:::

:::info updateData 仅发布方可调用
`updateData(newData)` 替换事件内部的数据快照，不修改已取出的副本，也不会通知监听方——让监听方收到新数据需要重新发布。
:::
