# TODO

## LandPolicy

状态检查策略与迁移相关待办的统一入口，行为规则见 [docs/design/LandPolicy.md](docs/design/LandPolicy.md)。

### 已知问题与待确认项

以下为迁移遗留的备忘，不是 `LandPolicy` 当前行为说明。

1. 递归删除退款对象：`LandPriceService::getRefundAmountRecursively` 汇总整棵子树价值，结算结构只有单个收款人，默认使用根领地主人。默认只有领地主人能新建子领地，付款者通常相同；唯一缺口是子领地转让后再新建子领地，此时主人与付款人不同。已在 `LandPolicy::validateRefund` 留 TODO，后续研究按人退款。
2. 系统归属领地入口：`LandManagerGUI` 仅在归属为 Player 或 Ownerless 时显示转让或设置领地主按钮，System 归属领地没有界面入口；命令系统已有 `to_bought` / `to_leased` 等入口，但未覆盖“将 System 领地分配给玩家并转普通领地”的完整流程。
3. 成员限制文案不准确：`validateAddMember` 拒绝非 Player 归属的领地并返回“无主领地不能添加成员”，但 System 与 PendingMigration 归属并非无主领地。
4. 历史数据兼容：`validateLeasedLand` 仅检查租赁状态不为 None，没有校验 `startAt < endAt` 等时间不变量，避免对历史数据造成额外阻塞；后续可加入数据修复检查。
5. 价格精度：领地购买价格存储为 `int`，经济金额与价格计算接口存在 `int64_t` 到 `int` 的转换，存在截断风险，新服务中留有 TODO。界面中的 `volume >= INT_MAX` 为早期 `int` 体积溢出保护的遗留，后续清理。

### 渐进迁移路径

1. 已完成：`service/v2` 中的 `LandService` 使用 `LandPolicy`；现有实现保持原样。
2. 后续将 `LeasingService` 的租赁创建、续租、冻结、回收、状态时间设置、买断转换、清理参数检查改为调用 `LandPolicy`。迁移时同步修正以下与策略不一致的旧行为：
   - `leaseLand` 未检查 2D/3D 租赁形态开关。
   - `renewLease` 允许 Expired 状态续租。
   - `toLeased` / `toBought` 缺少管理员身份与归属类型校验。
3. 后续将 `LandHierarchyService` 的买断制检查、子领地挂接检查与删除策略检查改为调用 `LandPolicy`。
4. 后续将 `LandManagementService` 与界面入口的状态判断统一替换为 `LandPolicy`，删除界面中重复的 `canOperLand` 等本地规则。
5. 每新增领地状态或业务动作，先补充到 `LandPolicy` 与本文档，再在调用方接入。
