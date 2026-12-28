# LandPolicy 状态检查策略

## 背景

领地同时具有多个相互独立的状态维度：空间形态（2D / 3D）、树层级（Ordinary / Parent / Mix / Sub）、持有模式（Bought / Leased）、租赁状态（None / Active / Frozen / Expired）、归属类型（Player / PendingMigration / System / Ownerless）与操作角色（Admin / Owner / Member / Actor）。业务动作需要同时满足多个维度的组合约束，例如创建、建子领地、调整范围、删除、转让、设无主、成员管理、退款、改名、改权限表、改传送点、租赁续租、冻结、回收、买断与租赁互转。

历史实现将这些检查分散在服务、界面、选区与校验器中，新增状态或动作时需要在多处补条件，容易出现规则重复、界面与服务判断不一致、入口遗漏检查等问题。

`LandPolicy`（`src/pland/land/policy/`，命名空间 `land`）集中维护这些规则，作为状态检查的唯一实现来源。

## 设计约束

- 无状态：所有方法为静态方法，不持有注册表、配置、价格服务或领地实例。
- 运行时数据全部由调用方传入：玩家、领地、范围、目标 UUID、注册表、层级服务、价格服务。
- 统一返回 `ll::Expected<>` 或 `ll::Expected<T>`。失败返回统一错误类型 `LandError`（infra 的通用错误 + 各模块独立错误码与分类），文案按调用方语言延迟生成。
- 只判断和计算检查结果，不修改领地、不发布事件、不做经济扣款、不启动选区或界面。
- 调用方负责执行副作用（经济结算、持久化、事件发布、选区流程）。

## 相关类型

| 类型 | 位置 | 用途 |
| --- | --- | --- |
| `LandRemovalPolicy` | `pland/enums/LandRemovalPolicy.h` | 删除策略：`CurrentOnly` / `Recursive` / `PromoteChildren` / `TransferChildren` |
| `LandRefundSettlement` | `pland/land/LandRefundSettlement.h` | 退款结算：`recipient` 收款玩家、`amount` 金额（0 表示无需退款） |
| `IErrorCategory` | `pland/infra/error/IErrorCategory.h` | 通用错误分类接口，按 locale 与上下文生成文案 |
| `ErrorCode` | `pland/infra/error/ErrorCode.h` | 类型擦除错误码，保存分类与模块内错误码值 |
| `Error` | `pland/infra/error/Error.h` | 通用 `ll::ErrorInfoBase` 实现，持有错误码与类型擦除上下文 |
| `LandError` | `pland/land/LandError.h` | `infra::Error` 别名与 `makeLandError` 辅助 |
| `LandPolicyErrorCode` | `pland/land/policy/LandPolicyError.h` | 策略检查失败原因枚举与分类实现 |
| `LandCreateErrorCode` | `pland/land/validator/LandCreateError.h` | 创建校验失败原因枚举与分类实现 |
| `LandServiceErrorCode` | `pland/service/v2/LandServiceError.h` | 服务流程失败原因枚举与分类实现 |

## 接口分组

### 基础权限与角色

| 方法 | 检查内容 |
| --- | --- |
| `validateManage` | 领地存在；操作者为领地主或管理员；无主领地仅管理员可管理 |
| `resolveRole` | 管理员优先；无主或冻结租赁领地为 `Actor`；否则依次判定 owner、member、actor |
| `validateOperable` | 在 `validateManage` 基础上限制非管理员操作租赁冻结或过期状态的领地 |

### 领地创建与修改

| 方法 | 检查内容 |
| --- | --- |
| `validatePlayerLandCount` | 玩家领地数量未超过上限；管理员默认豁免，可通过参数显式关闭豁免 |
| `validateCreateOrdinary` | 维度允许购买、2D/3D 购买模式启用、玩家领地数量上限；完整版本校验 owner 为合法 Player 持有者，并按 Land 的 owner/维度/类型追加范围合法性、禁止区、冲突、仅租赁区 |
| `validateCreateSub` | 父领地管理权限、子领地功能开关、父领地维度与购买模式、父领地非租赁、无主父领地仅管理员可创建、嵌套与数量限制；完整版本追加父子关系、范围合法性与子领地位置校验 |
| `validateResize` | 管理权限、普通领地、非租赁；完整版本追加新范围合法性、禁止区、冲突、仅租赁区 |
| `validateDelete` | 操作权限与租赁状态、删除策略与领地类型匹配、层级删除要求买断制、下属无主领地限制、退款结算 |
| `validateSetOwnerless` | 管理权限、无主功能开关、管理员限制、非无主非租赁、仅普通领地、退款结算 |
| `validateTransfer` | 操作权限与租赁状态、系统归属仅管理员可转让、目标合法性、不能转让给自己（管理员除外）、目标领地数量上限 |
| `validateAddMember` | 操作权限与租赁状态、领地须为玩家持有、目标有效且非主人非成员 |
| `validateRemoveMember` | 操作权限与租赁状态、目标是否为成员 |
| `validateSetName` | 操作权限与租赁状态、名称长度与换行规则 |
| `validateSetPermTable` | 操作权限与租赁状态 |
| `validateSetTeleportPos` | 操作权限与租赁状态、坐标位于领地范围内 |

### 退款

| 方法 | 检查内容 |
| --- | --- |
| `validateRefund` | 非租赁、归属类型为 Player、金额计算（无需退款时金额为 0） |

### 租赁

| 方法 | 检查内容 |
| --- | --- |
| `validateLeasedLand` | 领地存在、持有模式为 Leased、必须为普通领地（租赁与父子层级互斥）、租赁状态不为 None |
| `validateLeaseDuration` / `validateRenewDuration` | 租期位于 `duration.minPeriod` 与 `duration.maxPeriod` 之间 |
| `validateCreateLeasedLand` | 租赁功能启用、维度允许租赁、对应 2D/3D 租赁模式启用、租期合法、数量上限、范围合法、非禁止区、无冲突 |
| `validateRenewLease` | 租赁领地状态有效、未处于 Expired、续租天数合法、操作者为领地主或管理员 |
| `validateFreezeLease` | 租赁领地且处于 Active 状态 |
| `validateRecycleLease` | 租赁领地状态有效 |
| `validateLeaseStartAt` / `validateLeaseEndAt` | 租赁领地状态有效、时间戳合理、开始时间早于结束时间或结束时间晚于开始时间 |
| `validateToBought` | 仅管理员；租赁领地状态有效；非 PendingMigration（System 可转换） |
| `validateToLeased` | 仅管理员；租赁功能启用；非 PendingMigration；仅 Player 归属；普通非租赁领地；维度与模式允许；租期合法 |
| `validateCleanExpiredDays` | 过期天数非负 |

### 领地层级

| 方法 | 检查内容 |
| --- | --- |
| `validateBoughtLand` | 领地存在且为买断制领地；租赁领地不得参与层级关系 |
| `validateSubLandRelation` | 父子领地均为买断制、子领地为 3D 普通领地、父子同维度 |

## 归属类型说明

| 归属类型 | 含义 | 处理方式 |
| --- | --- | --- |
| Player | 正常玩家持有 | 按各业务规则检查 |
| PendingMigration | 旧版第三方插件数据导入的兼容状态，导入功能已移除 | 全部归属转换（互转、设无主、退款等）拒绝 |
| System | 租赁到期无人续期的归档状态 | 保留领地保护并移除主人与成员权限，等待管理员或第三方扩展处理；仅管理员可转让；可转买断，不可转租赁 |
| Ownerless | 无主领地 | 仅管理员可管理；只有普通领地能转为无主；无主父领地派生子领地仅管理员可操作 |

## 状态规则汇总

- 租赁领地必须为普通领地，不得拥有父领地或子领地，租赁状态不得为 None。
- 租赁冻结与过期状态下，非管理员不得执行修改类操作（改名、权限、成员、传送点、转让、删除等）；管理员不受限制。
- 租赁转让要求状态为 Active。
- 租赁领地删除不退还租金；买断制领地退款要求归属为 Player，退款对象为领地主人，是否支持离线由经济后端处理。
- 租赁过期（Expired）后不允许续租。
- 系统归属领地仅管理员可转让，可租赁转买断，不可直接转为租赁。
- 买断与租赁互转仅管理员可用；PendingMigration 一律不能转换；买断转租赁要求归属为 Player。
- 仅普通领地可转为无主领地；树中间和树末尾的领地不允许转为无主，避免无主状态与层级归属冲突。
- 无主父领地派生子领地仅管理员可操作；该限制只看直接父领地，不限制整棵树（派生出有主领地后，再新建三级子领地合法）。
- 子领地必须为 3D 领地并由父领地创建；删除策略必须与领地类型匹配：`CurrentOnly` 对应普通或子领地，`Recursive` 对应 Parent 或 Mix，`PromoteChildren` 对应 Parent，`TransferChildren` 对应 Mix。
- 递归删除与移交子领地时，非管理员操作要求下属不存在无主领地。
- 有效角色在无主或冻结状态下降级为 Actor，管理员身份优先。

## 遗留待办

已知问题、待确认项与渐进迁移路径统一记录在项目根目录 [TODO.md](../../TODO.md) 的 LandPolicy 板块。
