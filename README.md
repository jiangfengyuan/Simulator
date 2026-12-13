# MimiEnterprise · 企业经营模拟

当前源码默认打开 **经营世界开发预览**。第一次玩请点「广州商店首日」，跟随金色按钮完成进货、接待、开工、交付和日结。想做金融业，在「自选开局」里选信贷与银行、保险经纪或资产管理。三条路线都有可以立即收费的起步服务。

- 6 个起始年、22 类行业、24 条经营路线。开局和未来设点共用 426 个地点的名录，部分地点仅供查阅。可经营地点还按日期、行业和贸易条件检查准入。
- 默认经营与拟真经营都可以选择自由经营或 26 周挑战。可比较三套客群报价、核对交付期限，授权后按日或按周管理。每次调整员工预算和风险条件都由你确认。
- 时间可以暂停、按 1 / 4 / 16 倍运行或跳到下一事件。每日 20:00 结账。先亲自交付，再按岗位授权、安排回款，扩展到其他城市。
- [试玩手册](docs/world-guide.md) · [历史数据与许可](docs/world-sources.md) · [试玩和回归方案](docs/world-playtest.md) · [构建方法](docs/build.md)
- 图形版使用独立的 `Worlds/world-<slot>.sqlite3`。从命令行运行 `simulator_group --world --slot shop --start retail`，下次去掉 `--start retail` 继续同一进度。要进入下面介绍的周结算图形版，请运行 `MimiEnterprise --legacy`。

点击公司名称旁的放大镜或按 **Ctrl+K**（Mac 为 **⌘K**）搜索经营页面。输入「回款」按 Enter 可进入业务交付。搜索会暂停时钟，用空格继续经营。

## 经典周结算版

以下内容适用于旧版分支和已发布的 0.4.0 周结算玩法。

你有 12 万元、一家公司和 26 周时间。零售商要决定该拿多少钱备货，制造商要为还没收款的订单保留设备，软件公司则要在项目之间分配工时。可以自己谈合同，把采购或履约交给经理，也可以把不同公司的资金、设备和经营权放在一起安排。只有手动结算会推进一周。

**0.4.0 微缩沙盘版** 可以在本地离线游玩。你可以走进微缩企业园区的 4 栋楼、12 个部门，在总经理室坐到办公桌前，也可以切到经营终端集中处理事务。所有场景共用同一份账和同一个时间进度。

园区旁常驻一本经营簿，能对照报价、现金流和本周待办。按 B 收起或展开，拖动书脊调整宽度。打开显示设置，在分辨率优先、光照优先、帧率至上三档之间选择，也可固定昼夜和天气。季节每 13 个经营周变化一次。

按 **Ctrl+K**（Mac 为 **⌘K**）可以按事务找页面。例如输入「回款」，再按 ↓、Enter 直达往来账单。按 F2 打开经营终端，在同一张表上比较签约前后的余额、回款时间与预计期末现金。预览不会占用资金或产能。

## 先玩图形版

Apple 芯片 Mac 可从[本机构建与试玩说明](docs/macos.md)生成 `MimiEnterprise.app`。应用包内含 Metal 客户端、SDL 框架和中西文字体。当前包使用本地临时签名，跨机器分发需另行签名和公证。

Windows 将 `MimiEnterprise-0.4.0-gui-windows-*.zip` 完整解压到可写目录，启动 `MimiEnterprise.exe`。

在主菜单创办企业，从 22 个行业中选择零售。进入园区后，点击**交易中心 → 销售部 → 洽谈新订单 → 预览普通单**。确认后余额为 112,400 元。点击右上角「结算本周」，复核收支、确认后期末应有 125,080 元。按 Esc 可从周报回到销售部。

| 入口 | 能去哪里 |
| --- | --- |
| H 园区 | 进入总部大楼、交易中心、运营中心或财务楼 |
| O 办公桌 | 翻订单、查经理来信和往来账单、看集团 |
| C 城市 | 货运港办理采购，金融区查看资金，市政厅核对挑战进度 |
| M 世界地图 | 考察 8 座虚构城市，选择当地行业比较自建、投资和收购报价 |
| F2 经营终端 | 查现金、履约和资金时间线。F1 回到刚才的场景 |

点击物件或地点名称进入，右键或 Esc 逐级返回。滚轮放大后可拖动，0 复位。F12 打开操作指南。地图把现有行业分类呈现，城市之间沿用同一存档的市场条件，移动不耗时、不收费。

在经营终端点「公司更名」，按 Enter 保存。名称随存档和新建分支保留。旧版界面配置里的别名没有记录所属存档，可在更名时手动选「填入旧别名」。[图形版操作说明](frontend/README.md) · [本地打包与依赖](docs/packaging.md)

## 在文字版试玩零售第一周

打开可写文件夹中的 `simulator_group.exe`，输入行业代号 `retail`。从源码构建时可直接运行以下命令。其他平台和架构见[构建说明](docs/build.md)。

```powershell
.\scripts\build-windows.ps1 -Architecture x64
.\build\x64\Release\simulator_group.exe --slot retail-demo --start retail
```

在游戏内依次输入以下操作。

| 输入 | 将看到什么 |
| --- | --- |
| `order standard` | 看垫付、回款周和预计期末现金，可用 `cancel` 放弃 |
| `yes`，然后 `desk` | 签约后账面现金为 112,400 元，仍在第一周 |
| `week`，然后 `reports` | 周末收款 15,080 元，扣除费用 2,400 元，期末为 125,080 元 |
| `quit` | 关闭客户端。以 `--slot retail-demo` 重开即可恢复，无需再次指定开局行业 |

在另一个空槽使用 `--start manufacturing` 试同一操作。首周末还有 100,700 元，25,608 元尾款要到第三周结算时才能收到。安装包或源码均不包含玩家存档。

## 原生图形版

64 位图形版面向 Windows x64、Windows ARM64 和 Apple 芯片 Mac。可查阅[最低、推荐、极致与超级配置](docs/system-requirements.md)。游戏内打开「显示与性能 → 设备」，对照本机信息和各平台目标，再选择画质、检测本机或拖动分割线对比画面。可参考 [4K 真实帧复测](docs/graphics-results.md)了解光追、路径追踪、DLAA 和光线重建的开销。

使用 `-DSIMULATOR_BUILD_GUI=ON` 可构建 SDL3 客户端 `simulator_gui`。园区、办公室和经营终端共享真实会话，支持 22 行业开局、合同条款、经理、集团、周报和沙盒。

从 GitHub 克隆后，先按[开发机准备步骤](docs/packaging.md#在另一台开发机补齐依赖)准备 SDL，运行 `python scripts/prepare-macos.py --assets-only` 补齐中西文字体。本地源码 ZIP 已包含字体。场景、行业插画与图标由 C++ 实时绘制，不加载图片素材。

```powershell
cmake -S . -B build/gui-x64 -G "Visual Studio 18 2026" -A x64 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-x64 --config Release --parallel
.\build\gui-x64\frontend\Release\MimiEnterprise.exe
```

依赖版本、键盘操作、截图和平台验收见[图形前端说明](frontend/README.md)。默认关闭 GUI 开关时，原文字客户端和全部测试不依赖 SDL。

## 接下来可以玩什么

- **合同与资源**。普通单、加急单可分别谈数量、价格、预付和交付周。用 `resource` 备货或增购容量，`credit-resource` 可两周后付供应商款。22 个开局行业共用库存、设备和工时三类机制。
- **经理授权**。`policy` 按业务配置授权及支出边界。`log` 查计划与执行结果，`approve` 批准，`takeover` 收回事务。接管不抹掉旧合同。
- **集团经营**。`expand software` 自建全资业务，`invest` 买入股权，`acquire` 购买剩余股权，`upgrade` 扩大已有业务。新设公司需安排周转金。`unit 2` 选中子公司后可用 `fund 20000` 从总部划拨。加入资金池、独立经营、并入总部可以并存。每项写入操作均先预览，再用 `yes` 确认，`week` 直接结算。
- **挑战与沙盒**。第 26 周末集团现金至少 18 万元、贷款清零、累计收回至少十单尾款即通关。中途若一个独立受控钱包或整个资金池无力支付当周账款，挑战提前结束。通过后用 `sandbox` 或 `developer` 续玩。开发沙盒另有 `grant`、`market`。
- **对照实验**。`fork downturn` 创建不覆盖的新槽，当前会话留在原档。`open downturn` 切到副本，改变市场并继续经营，`compare main` 对照同周报表。全部指令见游戏内 `help`。

## 存档和开发

Mac 图形版在用户资源库的 `Application Support/Jiangfengyuan/Simulator` 下保存进度和偏好。Windows 图形版沿用工作目录下的 `gui-main.sqlite3`。两端集团文字版都在工作目录使用 `group-main.sqlite3`。从主菜单的「读取存档 → 导入副本」可将旧档或另一平台的已关闭存档导入新槽。图形版可用 `--save group-main.sqlite3` 打开已有集团档。旧版 `simulator` 及 `SIMULATOR 1` 文件格式均保留。运行 `simulator_group --slot migrated --import simulator-main.sav` 将旧档导入新槽。已知余额和应收照实迁移，未知来源和历史缺口会保留。Git 仓库使用 SHA-256 对象格式，本地存档没有加密。

| 开发入口 | 内容 |
| --- | --- |
| [架构与规则](docs/architecture.md) | 模块、现金和资源归属、结算顺序、经理决策与通关条件 |
| [会话接口与样例](docs/group-session.md) | 客户端如何查询、比较、确认和结算，以及如何区分预测、实绩与无历史 |
| [沙盘渲染和性能验证](docs/rendering.md) | Direct3D 12、Metal、硬件光追、可选重建与插帧、PIX 标记和本机验收 |
| [原生图形版](frontend/README.md) | 场景导航、键鼠操作、本地依赖和可复现的窗口验收 |
| [macOS 试玩与存档交换](docs/macos.md) | 原生打包、离线重启、备份恢复和双向逐表比较 |
| [平台构建与验收](docs/build.md) | Windows 三种架构与 Apple 芯片 Mac 的命令、已验证范围 |
