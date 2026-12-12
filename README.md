# 企业经营模拟

你有 12 万元、一家公司和 26 周时间。零售商要决定该拿多少钱备货，制造商要为还没收款的订单保留设备，软件公司则要在项目之间分配工时。可以自己谈合同，把采购或履约交给经理，也可以把不同公司的资金、设备和经营权放在一起安排。只有手动结算会推进一周。

**0.2.1 集团经营版可在本地离线游玩。** 图形版使用 SDL3 和 SDL_ttf，现代办公室与专业终端共用一份经营进度。另有两套独立文字客户端。

## 先玩图形版

完整解压对应架构的 `Simulator-0.2.1-gui-windows-*.zip` 到可写目录，运行 `simulator_gui.exe`。第一次可从 22 个行业开局。用 F1 和 F2 切换视图，Alt+S 预览普通单，Alt+C 确认，F9 打开结算确认。预览尚未处理时，先确认或取消再结算。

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

使用 `-DSIMULATOR_BUILD_GUI=ON` 可构建 SDL3 客户端 `simulator_gui`。办公室与专业终端共享真实会话，支持 22 行业开局、合同条款、经理、集团、周报和沙盒。

从 GitHub 克隆后，先按[开发机准备步骤](docs/packaging.md#在另一台开发机补齐依赖)准备 SDL、中文字体和运行纹理。本地源码 ZIP 已包含字体和纹理。

```powershell
cmake -S . -B build/gui-x64 -G "Visual Studio 18 2026" -A x64 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-x64 --config Release --parallel
.\build\gui-x64\frontend\Release\simulator_gui.exe --slot main --start retail
```

依赖版本、键盘操作、截图和平台验收见[图形前端说明](frontend/README.md)。默认关闭 GUI 开关时，原文字客户端和全部测试不依赖 SDL。

## 接下来可以玩什么

- **合同与资源**。普通单、加急单可分别谈数量、价格、预付和交付周。用 `resource` 备货或增购容量，`credit-resource` 可两周后付供应商款。22 个开局行业共用库存、设备和工时三类机制。
- **经理授权**。`policy` 按业务配置授权及支出边界。`log` 查计划与执行结果，`approve` 批准，`takeover` 收回事务。接管不抹掉旧合同。
- **集团经营**。`expand software` 自建全资业务，`invest` 买入股权，`acquire` 购买剩余股权，`upgrade` 扩大已有业务。新设公司需安排周转金。`unit 2` 选中子公司后可用 `fund 20000` 从总部划拨。加入资金池、独立经营、并入总部可以并存。每项写入操作均先预览，再用 `yes` 确认，`week` 直接结算。
- **挑战与沙盒**。第 26 周末集团现金至少 18 万元、贷款清零、累计收回至少十单尾款即通关。中途若一个独立受控钱包或整个资金池无力支付当周账款，挑战提前结束。通过后用 `sandbox` 或 `developer` 续玩。开发沙盒另有 `grant`、`market`。
- **对照实验**。`fork downturn` 创建不覆盖的新槽，当前会话留在原档。`open downturn` 切到副本，改变市场并继续经营，`compare main` 对照同周报表。全部指令见游戏内 `help`。

## 存档和开发

在当前工作目录中，图形版默认使用 `gui-main.sqlite3`，集团文字版默认使用 `group-main.sqlite3`。图形版可用 `--save group-main.sqlite3` 打开已有集团档。旧版 `simulator` 及 `SIMULATOR 1` 文件格式均保留。运行 `simulator_group --slot migrated --import simulator-main.sav` 将旧档导入新槽。已知余额和应收照实迁移，未知来源和历史缺口会保留。Git 仓库使用 SHA-256 对象格式，本地存档没有加密。

| 开发入口 | 内容 |
| --- | --- |
| [架构与规则](docs/architecture.md) | 模块、现金和资源归属、结算顺序、经理决策与通关条件 |
| [会话接口与样例](docs/group-session.md) | 客户端如何查询、比较、确认和结算，以及如何区分预测、实绩与无历史 |
| [提示词一 · 双视图](docs/kimi/01-native-ui.md) / [提示词二 · 游戏画面](docs/kimi/02-game-art.md) | 在本仓库打开 Kimi Code Desktop，按顺序复制给同一个会话 |
| [平台构建与验收](docs/build.md) | Windows 三种架构与 Apple 芯片 Mac 的命令、已验证范围 |
