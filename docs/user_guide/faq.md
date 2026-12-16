# 疑难解答

::: tip 找不到答案？

- 加入 [QQ 群](https://qm.qq.com/q/v2faa5B2xk) 提问
- 前往 [GitHub Issues](https://github.com/IceBlcokMC/PLand/issues) 反馈问题或提出建议
  :::

## 快速索引

- [如何让朋友在我的领地里一起玩？](#如何让朋友在我的领地里一起玩)
- [领地权限是怎么划分的？](#领地权限是怎么划分的)
- [如何开启经济系统？](#如何开启经济系统)
- [领地价格是怎么算的？](#领地价格是怎么算的)
- [修改配置文件后如何生效？](#修改配置文件后如何生效)
- [如何迁移领地数据？](#如何迁移领地数据)
- [如何查看数据库？](#如何查看数据库数据库可视化)
- [关于子领地](#关于子领地)
- [关于遥测](#关于遥测)

## 如何让朋友在我的领地里一起玩？

把朋友添加为**领地成员**即可：

1. 站在你的领地内执行 `/pland this`，打开**当前领地的管理界面**
2. 在管理界面中找到"添加成员"，输入朋友的游戏名

::: tip 提示

- `/pland this` 需要你是领地**主人**（或服务器管理员）才能使用
- `/pland mgr` 是**服务器管理员专用**的领地管理界面，普通玩家无法使用
  :::

添加后，朋友在领地内能做什么（能否破坏方块、开箱子等）由**权限表**决定，可在管理界面中调整。

## 领地权限是怎么划分的？

领地内的玩家按身份分为 4 级，从高到低：**操作员（Operator）** → **主人（Owner）** → **成员（Member）** → **访客（Actor）**，级别越高能做的事越多。

每个等级具体能做什么，见[术语表](/user_guide/glossary#权限相关)。

## 如何开启经济系统？

领地买卖默认**免费**（经济系统未启用时，购买/租赁不消耗游戏币）。如果你希望买地/租地**要花钱**，请按以下步骤开启：

1. 确认 `Config.json` 中 `economy.enabled` 为 `true`
2. 确认经济后端（`economy.backend`）已就绪：
   - `LegacyMoney` → 需要安装 [LegacyMoney](https://github.com/LiteLDev/LegacyMoney) 模组
   - `ScoreBoard` → 需要游戏内有对应名称的计分板
3. 确认 `business.bought.enabled`（买断制）或 `business.leasing.enabled`（租赁制）已开启
4. 确认玩家余额足够（可用 `/money` 等命令查询）

## 领地价格是怎么算的？

价格由 `Config.json` 中的**价格公式**算出，再依次乘以**维度倍率**和**折扣率**。

公式怎么写、有哪些变量和函数，见[配置文件：formula 价格表达式](/user_guide/config#formula-价格表达式)。

## 修改配置文件后如何生效？

修改 `Config.json` 或 `InterceptorConfig.json` 后，需要让 PLand 重新读取配置：

- 执行 `/pland reload` — 热重载配置
- 推荐 `ll reactivate PLand` — 完全重新加载 PLand（更彻底）

::: warning `/pland reload` 并非彻底重新加载数据，重载后可能存在状态不一致，推荐使用 `ll reactivate PLand`。
:::

## 如何迁移领地数据？

把旧服务端 `mods/PLand` 文件夹下的 `config` 和 `data` 文件夹复制到新服务端的 `mods/PLand` 文件夹下，然后启动服务器即可。

## 如何查看数据库？（数据库可视化）

PLand 的数据保存在 LevelDB 数据库中，你可以用 [QLevelDBViewer](https://github.com/engsr6982/QLevelDBViewer) 查看数据库内容。

::: warning 版本限制
**QLevelDBViewer 仅对 PLand 0.21.x 及以下版本可用**（数据库格式限制）。更高版本请使用内置的 DevTool 查看（见下方说明）。
:::

::: tip 内置 DevTool
从 v0.5.0 开始，PLand 内置了一个 DevTool 工具。如果你的设备有显示器（仅限 Windows 桌面环境），可以在配置中开启 `system.devTools`，然后使用 `/pland devtool` 唤起窗口，可视化查看、修改运行数据。

**0.22 及以上版本仅支持通过 DevTool 查看数据库。**
:::

::: warning 请不要随意修改数据库内容，否则会导致领地数据无法加载。
:::

## 关于子领地

子领地是在父领地内部划分出来的小领地，拥有独立的主人、成员和权限。普通领地、父领地、子领地等类型划分见[术语表](/user_guide/glossary#领地关系)。

使用规则：

1. 子领地独立于父领地
2. 子领地不支持重新选区
3. 删除父领地时，可以选择全部删除，或者把子领地提升为普通领地；删除中间层领地时，子领地会移交给上层父领地
4. 子领地支持多级嵌套，上限由 `business.bought.subLand.maxNestedDepth` 控制，PLand 最大支持 16 层
5. 子领地用 `/pland new sub_land` 创建，只能是 3D 领地；创建时父领地会显示为红色边框，子领地不能超出这个范围
6. 玩家站在多层嵌套的领地内时，最内层（子领地）的规则优先生效

## 关于遥测

- Q: 遥测会收集哪些数据？

遥测仅收集以下数据：模组版本、服务器版本、加载器版本、玩家数量、玩家平台、在线模式、核心数量、操作系统。

- Q: 遥测数据会发送到哪里？

所有数据匿名发送到 [bStats](https://bstats.org/plugin/bukkit/LeviLamina_PLand/27389)，用于统计模组使用情况。

- Q: 我可以关闭遥测吗？

可以，在 `Config.json` 中把 `system.telemetry` 设为 `false`。

- Q: 遥测会收集额外的敏感信息吗？

不会，遥测仅收集上述数据。如果你不放心，可以查看 PLand 的源代码确认。
