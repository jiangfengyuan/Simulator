# 让园区、办公室与经营终端共用同一个经营会话

CMake 前端目标链接 `group_session`，包含 [group_session.hpp](../src/group_session.hpp)。程序在一个进程内保存一份 `play::Session`。所有地点和经营终端共享选中的业务编号、输入条款及待确认的 `play::Preview`。首页、合同详情和审批箱读取同一版本。业务编号、合同编号和供应商账单编号属于不同类型，并不是数组下标。

客户端从 `group::Quote::maximumPrice` 读取客户在当前条款下允许的报价比例上限。从 `Desk::thisWeek.risk` 和 `Preview::effects().endOfWeek.risk` 分别读取当前方案和拟提交方案预计的资金缺口。以 `risk.company` 定位需要补足资金的业务，零表示没有预计缺口。多个独立钱包的资金不可简单相加来判断履约能力。

## 可直接接入的流程

```cpp
#include "group_session.hpp"

bool playFirstWeek(const std::string& newFile, std::string& error) {
    play::Session session;
    if (!session.create(newFile, "retail", error)) return false;
    group::Command cmd;
    cmd.company = 1;
    cmd.verb = "order";
    cmd.arg = "standard";
    auto offer = session.preview(cmd);
    if (!offer.effects().allowed) { error = offer.effects().reason; return false; }
    // 切换画面或取消时无需调用内核。只有玩家确认才执行下一行。
    if (!session.commit(offer, error)) return false;
    return session.settleWeek(session.query().revision, error);
}
```

已有槽调用 `open`。`create`、`importLegacy` 和 `forkTo` 均不会覆盖已有槽。创办时可用 `create(path, sector, error, name)` 将公司名与开局数据一起写入。名称无效时不会产生新档。`forkTo` 留在源会话，要在分支游玩时显式调用 `open`。

提交、结算和创建分支都会在 SQLite 事务中核对修订号、集团快照、公司、持股、履约合同及应付账单。即使另一个存档的修订号相同，这些数据有差异时也会拒绝写入。读取存档还会核对最近一周的回款金额、单数和已结合同。保存成功才切换内存状态。收到冲突提示后，请确认磁盘上的文件，再重新打开、报价并确认。预览不能跨会话或跨次打开复用。

## 页面怎样取数

| 页面 | 接口和字段 | 显示时注意 |
| --- | --- | --- |
| 创业与行业比较 | `sim::sectors()`、`sim::industryProfile(id)`、`sim::firstWeekQuote(id)` | 行业代号稳定，展示顺序不参与经济计算 |
| 业务办公桌 | `query(unit)` 的 `cash / wallet / committed / spendable`、`weeklyBudget / spent` | 分别显示账面、可调用钱包、未清供应商款、预留这些款项且受预算限制后的可安排额。资金池成员共享同一钱包，不可相加 |
| 客户合同 | `Desk.standard / rush` 给默认报价；修改 `cmd.terms` 后查看 `preview(cmd).effects().orderQuote` | `deliverWeek` 和 `due` 分别为交付和收尾款周；`cost` 为签约垫付，`advance` 为签约收到的钱。拒单也要显示原因，现金缺口可读 `cashShortfall` |
| 确认和组织变更 | `Effects.companies / postings / signedContracts / newBills / handover` | 对照持股、现金、债务、预算、库存、产能；并入列出未收合同、占用产能的合同和应付编号。`Contract.signer` 是签约时的法人，`unit` 是原业务；之后合并不会改写签约主体 |
| 当前与将来 | `Desk.receivable / dueThisWeek`、`receivingForDivisions`、`thisWeek.report`、`Effects.endOfWeek` | 后两者是按当前安排试算的集团周报。真实已结算记录从 `Session::reports` 读取。事业部代收额已包含在其业务应收中 |
| 经理审批箱 | `Desk.proposals`、`Company.policy / approved / dismissed`、`Session::auditPage` | 每步有动作、理由、放弃的选择、预计现金影响与 `needsApproval`。已批准也可能在结算前因报价变化失效。日志中 `contract` 关联实际签单和尾款 |
| 集团与筹资 | `query().companies / holdings`、`preview` 不同的 `expand / invest / acquire / upgrade` | 对每个候选从同一会话独立预览；显示成交前后权益和现金、能否控制日常经营、是否全资。当前持股规则见[架构](architecture.md) |
| 账簿 | `ledgerPage(offset,limit,...)`、`reports(firstWeek,limit,...)`、`contract(id,...)`、`payable(id,...,outstanding,...)` | 客户单据和供应商单据均可通过已结清编号查询。交易流水金额带正负号。归档保留创建时条款 |
| 挑战结果 | `Desk.challenge`、`query().ended / won / mode` | 展示现金、剩余贷款、累计完成数及出现资金缺口的业务。未到期供应商款单列。已通关才能选择续玩 |
| 分支与对照 | `forkTo`、`origin`、按起始周分别调用两槽的 `reports`、`play::compareWeeks` | `origin` 给出直接父槽文件名及当时的周和修订号，未知来源时 `known=false`。对照相同周；无历史时 `hasLeft / hasRight` 为假，显示「无记录」。资金或市场改变只影响本分支 |

`query()` 的引用只在下次成功修改之前有效。金额单位为整元，百分比为整数，第一周编号为 1。默认条款为一单位、基准价 100%、零预付、本周交付。预算 `-1` 表示不限额。历史分页从第 1 周或从零开始的流水/审计偏移读取，每次最多 1,000 条。滚动到更早历史时查询数据库；`State` 中的流水、审计和周报只有近期窗口。

## 验收与边界

[固定 JSON](../tests/fixtures/first-week.json)来自真正的经营规则。`simulator_group --fixtures` 可重新生成相同数据。`group_campaign` 测试逐字比对样例并从第一周走到两类沙盒；[会话测试](../tests/group_session_test.cpp)验证预览身份、重复提交、冲突与跨周尾款。

更名使用 `Command.verb="rename"`、`company` 和 `arg`。名称为单行 UTF-8 文本，最多 384 字节，空值恢复默认。读取 `Company.name` 和 `Change.nameBefore/nameAfter`，仍用数字编号索引合同和账单。更名同样经过预览、确认和修订校验。

图形版接入真实会话，未启用演示适配器。请使用 `--acceptance` 和独立测试目录验证窗口。没有图形设备时可运行 `gui_session_test`，验证跨视图的报价、存档、分支和写入失败。
