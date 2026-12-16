# 快速开始

Scripting <Badge type="warning" text="实验性" /> 是 PLand 内置的脚本运行时，基于 QuickJS 实现，用于编写领地相关的轻量脚本。PLand 自身的部分功能也由该运行时中的内置脚本实现，社区脚本与内置脚本使用相同的 API。

内置脚本不是通用脚本系统，不提供完整的游戏引擎能力；需要操作游戏内实体、方块等对象时，使用基于 [LegacyScriptEngine](/developer_guide/script/lrca/index) 的脚本。

## 快速开始：编写一个领地内飞行脚本

本节从零编写一个 脚本：玩家进入领地时自动获得飞行能力，离开领地或断开连接后收回。

### 创建脚本目录

在服务器的 `mods` 目录下创建文件夹 `land-fly`，包含 `manifest.json` 和 `index.js` 两个文件。

`manifest.json` 声明脚本信息，`type` 为 `pland-script` 表示该脚本交给 PLand 的内置脚本引擎加载：

```json
{
    "name": "land-fly",
    "entry": "index.js",
    "version": "0.0.0",
    "type": "pland-script",
    "dependencies": [
        {
            // 缺少依赖声明时，脚本可能先于 PLand 加载并失败
            "name": "PLand"
        }
    ]
}
```

### 脚本骨架

`index.js` 是入口模块，默认导出一个实现生命周期钩子的类：

```js
import { logger } from "@levilamina";

export default class Entry {
  onLoad() {
    logger.info("land-fly loaded");
  }

  onEnable() {
    logger.info("land-fly enabled");
  }

  onDisable() {
    logger.info("land-fly disabled");
  }
}
```

:::warning 时序要求
`onEnable` 之前不应访问 `@minecraft`、`@pland` 模块；事件、命令等的注册在 `onEnable` 调用之后进行。
:::

### 实现领地内飞行

在 `onEnable` 中订阅领地事件。完整代码如下：

```js
import { eventBus, logger } from "@levilamina";
import { AbilitiesIndex } from "@minecraft";
import { landRegistry, LandRole } from "@pland";

// 由本脚本开启飞行的玩家 / Players whose fly was granted by this script
const flying = new Set();

// 进入领地时授予飞行 / Grant fly when a player enters a land
function grantFly(ev) {
  // 已有飞行能力的玩家（如创造模式）不做处理 / Skip players who can already fly (e.g. creative mode)
  if (ev.player.canUseAbility(AbilitiesIndex.MayFly)) {
    return;
  }

  const land = landRegistry.getLandById(ev.landId);
  if (!land) {
    return;
  }

  // 管理员、主人、成员可获得飞行；非成员玩家与非玩家实体（Actor）跳过
  // Admins, owners and members get fly; skip non-members and non-player actors
  if (land.getEffectiveRole(ev.player.uuid) === LandRole.Actor) {
    return;
  }

  ev.player.setAbility(AbilitiesIndex.MayFly, true);
  flying.add(ev.player.uuid);
  ev.player.sendMessage("进入领地，你可以飞行了");
}

// 离开领地或断开连接时收回飞行 / Revoke fly when a player leaves a land or disconnects
function revokeFly(player) {
  // 仅收回由本脚本开启的飞行；生存 / 冒险模式下才收回，避免覆盖创造模式的飞行
  // Only revoke fly granted by this script, and only in survival / adventure mode to keep creative fly intact
  if (flying.has(player.uuid) && (player.isSurvival || player.isAdventure)) {
    player.setAbility(AbilitiesIndex.MayFly, false);
    flying.delete(player.uuid);
    player.sendMessage("离开领地，飞行能力已收回");
  }
}

export default class Entry {
  onLoad() {
    logger.info("land-fly loaded");
  }

  onEnable() {
    logger.info("land-fly enabled");

    eventBus.subscribe("PlayerEnterLandEvent", (ev) => grantFly(ev));
    eventBus.subscribe("PlayerLeaveLandEvent", (ev) => revokeFly(ev.player));
    eventBus.subscribe("PlayerDisconnectEvent", (ev) => revokeFly(ev.player));
  }

  onDisable() {
    logger.info("land-fly disabled");
  }
}
```

实现要点：

- `PlayerEnterLandEvent` 携带 `ev.player` 与 `ev.landId`，先检查 `canUseAbility(MayFly)`，已有飞行能力的玩家（如创造模式）不做处理
- 通过 `landRegistry.getLandById` 取领地对象，`getEffectiveRole` 返回玩家的有效角色；`LandRole.Actor` 表示非成员玩家与非玩家实体，跳过
- `flying` 集合记录由本脚本开启飞行的玩家，玩家离开领地或断开连接时收回，且只在生存 / 冒险模式下收回，避免覆盖创造模式的飞行状态

### 加载与测试

启动服务端后脚本自动加载。进入领地收到「你可以飞行了」提示且可以飞行，离开领地后收到收回提示，即表示脚本工作正常。

内置脚本支持热重载，修改代码后使用 `ll reload land-fly` 命令重载。

::: tip
PLand 内置脚本卡死时，使用 `pland reload scripts` 命令重载内置脚本。
:::

完整示例见仓库中的 [test-pland-script](https://github.com/IceBlcokMC/PLand/blob/main/tests/test-pland-script/index.js)。

## 事件与 API

`eventBus` 可订阅 PLand 领地事件与 LeviLamina 的部分玩家事件。

`@levilamina`、`@minecraft`、`@pland`、`@runtime` 模块的完整 API（包括事件列表与事件字段）以类型定义为准，见 PLand 仓库的 [`src-scripts/types`](https://github.com/IceBlcokMC/PLand/tree/main/src-scripts/types) 目录。

进阶阅读：[事件系统指南](/developer_guide/script/builtin/guide/events)、[Bridge 指南](/developer_guide/script/builtin/guide/bridge)。

## TypeScript 支持

推荐使用 TypeScript 编写脚本，以获得类型检查与补全。

脚本的工程结构：

```bash
land-fly
├─ manifest.json
├─ tsconfig.json
├─ src
│  └─ index.ts
└─ types
```

`tsconfig.json` 参考（按项目需求调整）：

```json
{
  "include": ["src/**/*.ts", "types/**/*.d.ts"],
  "exclude": ["node_modules"],
  "compilerOptions": {
    "outDir": "build/.dist",
    "rootDir": "src",
    "target": "ES2022",
    "lib": ["ES2022"], // 仅包含 ES2022 标准库
    "module": "esnext",
    "moduleResolution": "bundler",
    "verbatimModuleSyntax": true,
    "isolatedModules": true,
    "strict": true,
    "sourceMap": true
  }
}
```

## 注意事项

1. 仅支持 ES module 语法，不支持 CommonJS、AMD 等其它模块语法
2. 默认启用严格模式，脚本需遵循严格模式的要求
3. 脚本基于事件驱动编写，避免热重载引入副作用
