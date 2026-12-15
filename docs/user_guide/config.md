# 领地配置文件

PLand 的配置文件都是 JSON 格式，位于 `mods/PLand/config` 目录下。

::: warning 编辑提示

- 请使用支持 JSON 的编辑器（如 VS Code、Notepad++），**不要用记事本**，否则可能损坏配置文件。
- 修改后执行 `/pland reload` 热重载。热重载不彻底，稳妥起见推荐 `ll reactivate PLand` 完全重载。
  :::

拦截器的配置（`InterceptorConfig.json`）单独一篇：[拦截器配置文件](/user_guide/interceptor)。

## Config.json 完整示例

配置项的作用都写在注释里，按需修改即可：

```json
{
    "version": 35, // 配置文件版本，请勿修改
    "economy": {
        "enabled": false, // 是否启用经济系统（未启用时买地/租地免费）
        "backend": "LegacyMoney", // 经济后端：LegacyMoney 或 ScoreBoard
        "scoreboardName": "Scoreboard", // 计分板对象名称
        "currencyName": "Coin" // 经济名称
    },
    "selector": {
        "item": "minecraft:stick", // 用于选点的物品
        "alias": "木棍" // 物品别名
    },
    "features": {
        "landTeleport": true, // 是否启用领地传送
        "draw": {
            "enabled": false, // 是否注册 /pland draw 命令（圈地时的选区边框始终自动显示，不受此开关影响）
            "range": 64, // 单次绘制范围 (以玩家为中心)
            "backend": "DebugShape", // 绘制后端 DebugShape 或 DefaultParticle

            // 颜色配置，仅在绘制后端为 DebugShape 时有效
            "color": {
                "onSelectorConfirm": "#FF00FF",             // 选区确认后的颜色
                "onResizeLandDrawOldRange": "#FF0000",      // 调整领地大小时绘制旧范围的颜色
                "onCreateSubLandDrawParentLand": "#FFFF00", // 创建子领地时绘制父领地的颜色
                "onUseCommandDrawCurrentLand": "#00FF00",   // 使用命令时绘制当前领地的颜色
                "onUseCommandDrawNearLand": "#00FFFF"       // 使用命令时绘制附近领地的颜色
            }
        },
        "notifications": {
            "enterLandTip": true, // 进入领地提示
            "bottomContinuousTip": true, // 底部持续提示
            "bottomTipCycle": 1 // 底部提示刷新周期(秒)
        },
        "ownerless": {
            "enabled": true, // 是否启用无主领地功能
            "keepMembersWhenSetOwnerless": false, // 设置无主领地时是否保留领地成员
            "allowSetOwnerlessByOwner": true // 是否允许领地主人设置无主领地
        }
    },

    // 全局约束，影响所有玩家、领地
    "constraints": {
        "maxLandsPerPlayer": 20, // 每个玩家最大领地数量
        "nameRule": {
            "minLen": 1, // 领地名最小长度
            "maxLen": 32, // 领地名最大长度
            "allowNewline": false // 是否允许换行符
        },
        "size": {
            "minSideLength": 4, // 最小领地边长(X或Z轴的最小跨度)
            "maxSideLength": 60000, // 最大领地边长 (X或Z轴的最大跨度)
            "minHeight": 1 // 最小领地高度 (Y轴跨度)
        },
        "spacing": {
            "minDistance": 16, // 独立领地之间的最小间距
            "includeY": true // 间距计算是否包含 Y 轴
        },
        "forbiddenRanges": [], // 禁止创建领地的范围
        "leaseOnlyRanges": [] // 仅租赁领地范围
    },
    "business": {
        /**
         * 维度价格倍率
         * - key: 维度 ID value: 倍率
         * - 未配置的维度默认倍率为 1.0
         */
        "dimensionalPriceMultiplier": {},

        // 折扣率，价格计算的最后一个环节相乘，有效范围 0.01 ~ 1.0
        "discountRate": 1.0,

        "bought": {
            // 退款率，有效范围 0.01 ~ 1.0，越高退款越多
            "refundRate": 0.9,
            "allowDimensions": [ // 允许购买的土地维度列表
                0,
                1,
                2
            ],
            "mode3D": { // 3D 立体领地购买配置
                "enabled": true, // 是否启用
                "formula": "square * 8 + height * 20" // 价格公式
            },
            "mode2D": { // 2D 平面领地购买配置
                "enabled": true,
                "formula": "square * 25"
            },
            "subLand": {
                "enabled": false, // 是否启用子领地特性
                "maxNestedDepth": 6, // 子领地最大嵌套深度(最大16)
                "maxSubLandsPerLand": 6, // 每个领地最多可创建多少个子领地
                "minSpacing": 8, // 子领地之间的最小间距
                "minSpacingIncludeY": true, // 子领地之间的最小间距是否包含Y轴
                "formula": "square * 8 + height * 20" // 价格公式
            }
        },
        "leasing": {
            "enabled": false, // 是否启用租赁功能
            "allowDimensions": [ // 允许租赁的土地维度列表
                0,
                1,
                2
            ],
            "mode3D": {
                "enabled": true,
                "formula": "(square * 2 + height * 5)" // 3D 领地每日租金公式
            },
            "mode2D": {
                "enabled": true,
                "formula": "(square * 8)" // 2D 领地每日租金公式
            },
            "duration": {
                "minPeriod": 7, // 最小租期（天）
                "maxPeriod": 30, // 最大租期（天）
                "renewalAdvance": 3 // 续约提前天数
            },
            "freeze": {
                "days": 7, // 冻结持续天数
                "penaltyRatePerDay": 0.05 // 每日罚金比例（5%）
            },
            "recycle": {
                "mode": "TransferToSystem", // 领地回收处理方式 (TransferToSystem | Delete)
                "keepMembers": false, // 回收时是否保留领地成员(仅 TransferToSystem 模式有效)
            },
            "notifications": { // 到期/续期提醒
                "loginTip": true, // 登录时是否显示提示
                "enterTip": true // 进入土地时是否显示提示
            }
        }
    },
    "system": {
        "telemetry": true, // 是否启用遥测（详见 FAQ「关于遥测」）
        "devTools": false // 是否启用开发者工具 (此工具依赖 OpenGL3 & Windows 桌面环境，请确保环境支持)
    }
}
```

::: warning 经济前置

- `backend` 用 `LegacyMoney` 时，需要额外安装 [LegacyMoney](https://github.com/LiteLDev/LegacyMoney) 插件
- `backend` 用 `ScoreBoard` 时，需要游戏内有对应名称的计分板

价格的计算顺序：公式算出原始价格 → 乘以维度倍率 → 乘以折扣率。
:::

## formula 价格表达式

价格公式支持使用以下**变量**和**函数**动态计算价格：

|  常量  |   描述   |
| :----: | :------: |
| `height` | 领地高度 |
| `width`  | 领地宽度 |
| `depth`  | 领地深度(长) |
| `square` | 领地面积 |
| `volume` | 领地体积 |
| `dimensionId` | 维度 ID |

随机数函数：

|        函数        |             原型             |  返回值  |                描述                |
| :----------------: | :--------------------------: | :------: | :--------------------------------: |
|    `random_num`    |        `random_num()`        | `double` |   返回一个 `[0, 1)` 之间的随机数   |
| `random_num_range` | `random_num_range(min, max)` | `double` | 返回一个 `[min, max)` 之间的随机数 |

示例：

```json
"formula": "square * random_num_range(10, 50)" // 领地面积乘以 [10, 50) 之间的随机数
```

::: tip
价格公式基于 [exprtk](https://github.com/ArashPartow/exprtk) 实现，除上述变量和函数外，exprtk 支持的函数和运算符均可使用。
:::
