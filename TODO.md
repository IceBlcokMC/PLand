# TODO

## LandPolicy

状态检查策略相关待办的统一入口，行为规则见 [docs/design/LandPolicy.md](docs/design/LandPolicy.md)。

### 已知问题与待确认项

1. 递归删除退款对象：`LandPriceService::getRefundAmountRecursively` 汇总整棵子树价值，结算结构只有单个收款人，默认使用根领地主人。默认只有领地主人能新建子领地，付款者通常相同；唯一缺口是子领地转让后再新建子领地，此时主人与付款人不同。已在 `LandPolicy::validateRefund` 留 TODO，后续研究按人退款。
2. 系统归属领地入口：`LandManagerGUI` 仅在归属为 Player 或 Ownerless 时显示转让或设置领地主按钮，System 归属领地没有界面入口；命令系统已有 `to_bought` / `to_leased` 等入口，但未覆盖“将 System 领地分配给玩家并转普通领地”的完整流程。
3. 成员限制文案不准确：`validateAddMember` 拒绝非 Player 归属的领地并返回“无主领地不能添加成员”，但 System 与 PendingMigration 归属并非无主领地。
4. 历史数据兼容：`validateLeasedLand` 仅检查租赁状态不为 None，没有校验 `startAt < endAt` 等时间不变量，避免对历史数据造成额外阻塞；后续可加入数据修复检查。
5. 界面遗留：`volume >= INT_MAX` 为早期 `int` 体积溢出保护的遗留，后续清理。
6. `LeasingService::toBought` / `toLeased` 尚未接入 `LandPolicy::validateToBought` / `validateToLeased`，缺少操作者身份参数，待确定接口后接入。
