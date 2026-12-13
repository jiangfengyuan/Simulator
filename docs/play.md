# 经营世界快速试玩

在可写目录运行 `simulator_group --world --slot shop --start retail`。依次输入 `suggest` 和 `yes`，重复三次完成进货、确认需求和开工。输入 `decision` 等到收银，输入 `suggest` 和 `yes` 交付，再用 `next`、`reports` 看日结。下次运行 `simulator_group --world --slot shop` 继续。图形和文字界面共用新世界规则。新建时可加 `--difficulty realistic` 选择拟真经营，或加 `--challenge` 参加 26 周挑战。输入 `compare` 对照客户报价，`jobs` 看交付状态，`insights` 复盘近一周和近一个月的经营。详见[经营世界试玩手册](world-guide.md)。

详细操作见 [试玩手册](world-guide.md)和[数据说明](world-sources.md)。文字便携包内两份文件位于 `docs` 文件夹。

## 原集团经营版快速试玩

解压到可写文件夹，打开 `simulator_group.exe`。在行业列表中输入 `retail` 开一家零售公司。若之前已有默认存档，会直接回到上次的进度。

1. 输入 `order standard`。你会看到普通单的垫资和回款预测。输入 `cancel` 可以放弃，现金不变。
2. 再输入 `order standard`，然后输入 `yes` 签约。打开 `desk`，此刻现金为 112,400 元，仍在第一周。
3. 输入 `week` 结算。第一周收回 15,080 元，扣 2,400 元运营费，期末现金为 125,080 元。输入 `reports` 或 `books` 可核对来源。
4. 第二周可以试试把补货交给经理。输入 `policy 5000 30000 100 5 0 0 1 0`，再用 `yes` 授权。此方案保留 30,000 元现金，经理只管采购。输入 `desk` 查理由；用 `takeover`、`yes` 可以随时收回。

`help` 查看所有经营指令。`quit` 退出，无需另行保存。集团进度在当前工作目录的 `group-槽名.sqlite3`。要保留一个实验起点，输入 `fork lab`。当前仍留在原档，可输入 `open lab` 进入副本。每个槽需在一个可写目录中运行。

`simulator.exe` 是独立的经典版。需要迁移时使用 `simulator_group.exe --slot migrated --import simulator-main.sav` 写入新槽，原件保留。本包还包含 `dx12_probe.exe`，可独立测试 Direct3D 12。当前可玩的两个客户端均为文字版。
