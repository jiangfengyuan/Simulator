# MimiEnterprise · 经营世界开发预览

请把 Windows 便携包完整解压到可写目录，双击 `MimiEnterprise.exe`。保留同目录 DLL、`assets` 和 `docs`。主菜单点「广州商店首日」学习收银和结账，点「自选开局」选择城市、年代、行业和难度。默认经营可以申请一次救助。拟真经营中，欠款逾期满 14 天会自动清算。新世界保存在工作目录的 `Worlds` 文件夹里。

随附的 `docs/world-guide.md` 解释了每种金融业务的收入来源、上手步骤、经营时钟与员工授权。`docs/world-sources.md` 列出了来源、许可及模拟边界。源码仓库中请从根目录打开同名文档。

经营中按 Ctrl+K 或 ⌘K 搜索页面，支持中文事务、快捷键和英文别名。方向键选择，Enter 前往，Esc 取消。打开搜索会暂停时钟，空格可继续。

## 旧版 0.4.0 周结算

用 `MimiEnterprise.exe --legacy` 进入以下界面。

使用 Windows 图形便携包时请完整解压到可写目录，再双击同一目录中的 `MimiEnterprise.exe`。保留旁边的 DLL 和整个 `assets` 文件夹。已有进度时，在原工作目录运行或用 `--save` 指向原 SQLite 文件。

`simulator_gui` 是使用 SDL3 和 SDL_ttf 的本地 2.5D 客户端。游戏与界面使用 C++14，64 位原生设备层使用 C++20。世界地图、城市、园区、部门、办公桌与经营终端共用一份 `play::Session`、当前公司、订单条款和 `play::Preview`。前端不解析 CLI 文本，也不实现报价或结算规则。

在园区和室内，管理簿列出客户订单、经理来信和到期账单。对照当前现金、预计收款和预计期末余额，点击普通单或加急单就能打开真实预览。拖动书脊调整宽度，窄窗口可用 B 打开浮动管理簿。显示设置可切换三种画质偏好、固定时刻、天气、文字大小和环境动效。真实渲染帧与插帧分别计数，操作和存档只接受实际输入。

## 从园区开始

双击启动后可创办企业、继续最近一局，或按最近保存时间选择存档。创办时可自定名称、选择存档槽，从 22 个行业中挑选起点，也可将两三个候选加入对比。首次游玩推荐零售与电商。

点击建筑本身或名称，在楼层中选择房间，再选择工作台。首单走**交易中心 → 销售部 → 洽谈新订单 → 预览普通单**。核对预付、垫付和回款周，再点「确认签约」。右上角「结算本周」会先展示收支和潜在缺口，第二次确认才进入下一周。

| 园区地点 | 房间与经营入口 |
| --- | --- |
| 总部大楼 | 总经理室进入办公桌和终端。经理办公室处理授权、审批和日志。董事会议室比较投资、收购和组织方案 |
| 交易中心 | 销售部谈条款和查合同。履约部追踪交付与回款。展厅可到世界地图考察行业 |
| 运营中心 | 备货车间、制造车间或项目组随业务资源类型变化。仓储或资源调度室管理采购和供应商账单。质检或项目验收室核对合同和周报 |
| 财务楼 | 资金部查借款、周预算及流水。结算部查看应收应付。档案室查询历史周报和账本 |

在世界地图将鼠标移到城市上，或用 Tab 选中城市，查看所在区域和代表行业。选择城市可到货运港采购、到金融区查资金、到交易区谈合同、到市政厅查进度。科技园的「比较报价」进入集团扩张页。鹭湾市是总部所在城市。八座城市均为虚构地点，沿用同一套经营规则与市场条件，地图用于选择地点和行业。旅行不产生额外费用与收入。

## 阅读账本

管理簿的报价支持悬停和键盘焦点预览。经营终端同时展示普通单与加急单的现金影响，来源是同一个经营会话的试算结果。查看两种基础报价不会覆盖自己改过的谈判条款。

页面标题用思源宋体和 Source Serif 4。正文及控件用思源黑体 Regular 和 Medium，西文与财务数字用 IBM Plex Sans Regular 和 SemiBold。金额右对齐，数字等宽。标题缺字时再尝试完整的简体中文思源黑体。所有字形都由 SDL_ttf 在本地排版。

## 键鼠操作

| 按键 | 功能 |
| --- | --- |
| M、C、H、O | 世界地图、城市、企业园区、总经理办公桌 |
| 1 至 8 | 按地点标号进入城市、建筑、房间或工作台 |
| 滚轮、加减键 | 缩放场景。放大后可拖动或用方向键平移，0 复位 |
| B | 收起或展开本周管理簿 |
| Ctrl+F11 | 打开或关闭性能图表。详细 GPU 耗时见显示与性能中的设备页 |
| V | 收起或常显地点名称。收起后仍可直接点物件或使用数字键 |
| Esc、鼠标右键 | 在地图中逐级返回并恢复上一层镜头。Esc 也可关闭面板和取消预览 |
| F1、F2 | 返回空间场景、进入经营终端。已在场景内时再按 F1 回园区 |
| F3 至 F8 | 经理、集团、周报、沙盒、订单、资金 |
| Alt+S、Alt+R | 预览普通单、加急单 |
| Alt+C、Alt+X、Alt+Q | 确认预览、取消预览、重新报价 |
| F9 | 打开本周结算确认。先确认或取消待处理的预览 |
| F10、F11、F12 | 切换 100% 或 150% 文字、保存截图、查看经营指南 |
| Alt+Enter | 切换全屏。显示设置还可停止环境动效 |
| Tab、Shift+Tab、Enter | 前移或后移键盘焦点、激活选中项 |
| Ctrl+K 或 ⌘K | 快速前往。搜索中文、快捷键或英文别名，用 ↑↓ 或 Tab 选择，Enter 打开，Esc 返回。输入法选词期间不会触发跳转 |
| 方向键 | 非地图页面按控件位置移动焦点，优先本行或本列 |
| PageUp、PageDown、滚轮 | 翻阅面板。可点按或拖动滚动条，用 Home、End 直达两端 |
| 输入框 | 单击放置光标，双击全选。按钮按下后可移出再松开，取消操作 |

视图、字号、地点名称与环境动效偏好保存在本地 `simulator_gui.cfg`。可用 `--preferences <路径.cfg>` 指定独立的偏好文件，文件上限为 128 KiB。`--text-scale 100` 和 `--text-scale 150` 可覆盖启动字号。镜头、环境动画、地点切换都不会改写经营状态。使用 F1 和 F2 切换视图时保留待确认的预览。

## 构建与启动

从 GitHub 克隆后，先按[依赖说明](../docs/packaging.md#在另一台开发机补齐依赖)准备 SDL 和字体。在 Windows 或 Mac 上运行 `python scripts/prepare-macos.py --assets-only` 即可准备并核对全部字重。

在仓库根目录使用 Visual Studio 2026 C++ 工具、Windows SDK 和 CMake 4.2+：

```powershell
cmake -S . -B build/gui-x64 -G "Visual Studio 18 2026" -A x64 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-x64 --config Release --parallel
ctest --test-dir build/gui-x64 -C Release --output-on-failure
.\build\gui-x64\frontend\Release\MimiEnterprise.exe
```

不传参数进入主菜单。原生 3D 设备初始化失败时可使用 `--compat` 启动轻量版。固定依赖、厂商 SDK 的独立本机构建和 `--graphics-check` 见[沙盘渲染说明](../docs/rendering.md)。指定 `--slot`、`--start` 或 `--save` 时跳过菜单。如果目标文件已存在，会直接恢复，`--start` 不覆盖已有存档。使用 `--save` 时，新分支和对照槽都位于该存档所在目录。以下命令指定独立的制造业存档。

```powershell
.\build\gui-x64\frontend\Release\MimiEnterprise.exe --slot factory --start manufacturing
```

其他 Windows 架构：

```powershell
cmake -S . -B build/gui-win32 -G "Visual Studio 18 2026" -A Win32 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-win32 --config Release --parallel
cmake -S . -B build/gui-arm64 -G "Visual Studio 18 2026" -A ARM64 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-arm64 --config Release --parallel
```

Apple 芯片 macOS 使用固定版本的 arm64 框架和 Metal。开发构建按下列步骤进行，离线准备与用户目录见 [macOS 说明](../docs/macos.md)。

```sh
python3 scripts/prepare-macos.py
cmake --preset mac-arm64-gui
cmake --build --preset mac-arm64-gui --parallel
ctest --preset mac-arm64-gui --output-on-failure
open build/mac-arm64-gui/frontend/MimiEnterprise.app
```

Mac 上可按 Command+逗号打开设置，按 Command+Shift+S 保存截图，也可点击设置页的「保存截图」。名称输入支持 Command+A、C、X、V 以及 Command+左右方向键。拼音组合期间回车交由输入法处理。点击底部导航、右上角结算、设置和帮助按钮即可使用没有独立功能键的键盘。

`SIMULATOR_BUILD_GUI` 默认关闭，原 CLI、SQLite 和 CTest 不需要 SDL。Windows 构建后目标目录包含 `assets/`、`SDL3.dll` 与 `SDL3_ttf.dll`，可从该目录离线启动。运行时不访问网络、远程字体、账号或浏览器服务。

在解压后的便携目录中启动零售样例。

```powershell
.\MimiEnterprise.exe --slot main --start retail
```

`out/MimiEnterprise-0.4.0-SHA256SUMS.txt` 记录本次各 ZIP 的 SHA-256。请使用版本号一致的程序、DLL 和清单。

## 固定依赖

| 组件 | 版本 | 来源 | SHA-256 |
| --- | --- | --- | --- |
| SDL3 VC 开发包 | 3.2.16 | `libsdl-org/SDL` `release-3.2.16` | `05c63e401c388cf3cc822d57d28753301428895677b495a43c2e9ac5f0fa84ff` |
| SDL3_ttf VC 开发包 | 3.2.2 | `libsdl-org/SDL_ttf` `release-3.2.2` | `67805c5babfc49ca0c56882dc9b8cabbcdd1e6f9edde10ddac91ddb38f3afb8c` |
| 四个字体家族 | 六份原版 OTF | Adobe、IBM | [逐文件版本和校验值](fonts.json) |
| SQLite | 3.55.0 | 项目原有 `third_party/sqlite` | 见原项目 |

SDL 使用 zlib 许可。四个字体家族都采用 SIL Open Font License 1.1。许可随 `assets/` 分发。CMake 对 SDL 与 SDL_ttf 都使用精确版本检查。

## 真实验收

```powershell
.\build\gui-x64\frontend\Release\MimiEnterprise.exe --acceptance --output-dir out/gui-acceptance
```

验收入口驱动同一个窗口与按钮逻辑，创建独立的真实 SQLite 槽，并用 SQLite 独占写锁制造保存失败。它不是演示适配器，不使用固定经营状态，也不读写玩家槽。每次运行选择新的空输出目录，截图和报告遇到同名文件会停止。结果写入 `out/gui-acceptance/acceptance.txt`，截图写入同一目录。x86 对应目录为 `out/gui-acceptance-x86/`。

用两个独立进程检查首周存档能否恢复。请在新目录运行，预期第二个进程输出 `Resume check: week=2 cash=125080`。

```powershell
.\build\gui-x64\frontend\Release\MimiEnterprise.exe --acceptance --acceptance-limit 5 --output-dir out/restart --save out/restart/check.sqlite3
.\build\gui-x64\frontend\Release\MimiEnterprise.exe --save out/restart/check.sqlite3 --expect-week 2 --expect-cash 125080 --quit-after-frames 5
```

`--acceptance-limit` 只用于 `--acceptance`。重启检查需要 `--quit-after-frames`，现金可为负数。检查已有存档时，即使传入 `--start`，缺少目标文件也会报错。要验证导入结果，可使用 `--import 原文件 --slot 新槽位` 配合上述重启检查参数。

验收覆盖以下流程。

- 地图覆盖 22 个行业。逐一进入 4 栋楼的 12 个房间，点击 24 个工作台，核对目标页和账面状态。测试镜头恢复和隐藏地名后的物件点击。
- 点击交易中心外墙、进入销售部、洽谈、预览、签约、手动结算、查看周报和返回销售部。
- 零售从 120,000 元开局，签后 112,400 元，第一周末 125,080 元，第一周实际尾款 15,080 元。
- 制造从 120,000 元开局，签后 105,000 元，第一周末 100,700 元。前两周无尾款，第三周实际尾款 25,608 元。
- 办公室预览、终端确认、手动结算；跨视图取消、重复确认、资金不足、锁库保存失败、重开恢复。
- 纯键盘合同流程、720×480、900×600、720×880、1440×540、150% 和 200% 文字、长中文公司名。
- 搜索回款、中文输入法选词、混排光标定位、方向键与弹窗焦点恢复、鼠标移出取消、拖动滚动条和财务数字宽度。
- 仅授权零售补货、经理审批和实际日志；自建公司、并入预览、同周分支对照。
- Windows 11 的历史 x64、x86 窗口验收使用 Direct3D 12。当前跨平台 CI 单独检查编译、打包和会话测试。
- 含 Python 的独立核心构建有 13 项 CTest。
- Windows 11 ARM64 原生测试已覆盖 WARP 软件渲染。Snapdragon X Plus 与 RTX Spark 的硬件加速仍需实测。可从「显示与性能 → 设备」查阅[三平台配置表](../docs/system-requirements.md)。Apple 芯片的桌面验收命令和旧版记录见 [macOS 说明](../docs/macos.md)。

## 实现与运行资源

| 文件 | 职责 |
| --- | --- |
| `frontend/CMakeLists.txt` | 构建原生 GUI、固定版本依赖和部署文件 |
| `main.cpp`、`options.cpp`、`files.cpp` | 启动参数校验、用户目录及文件导入 |
| `game.*`、`app.*`、`ui.cpp`、`finder.cpp` | 共享经营会话、输入、窗口、分层控件和键盘焦点 |
| `places.*`、`locations.cpp` | 空间导航、相机、行业入口、物件和标牌的点击区域 |
| `graphics/`、`geography.*` | 程序化建筑、办公室、交通、世界地图、材质与光影、Direct3D 12 和 Metal |
| `journal.cpp`、`display.cpp`、`graphics_check.cpp` | 经营簿、显示设置、性能统计和图形验收 |
| `drawing.hpp`、`isometric.*`、`renderer.*` | 批量几何绘制、轴测投影、超采样和中文文字 |
| `campus.cpp`、`interiors.cpp`、`city.cpp`、`world.cpp` | 企业园区、剖面楼层、部门近景、城市、世界航线 |
| `scenery.cpp`、`harbor.cpp`、`workplace.cpp`、`office.cpp` | 开场海港、创业、办公桌、终端 |
| `icons.cpp`、`industries.cpp` | 图标与行业绘制 |
| `orders.cpp`、`pages.cpp`、`records.cpp`、`dialogs.cpp` | 订单、资金、经理、集团、报表与确认 |
| `acceptance.cpp` | 原生窗口、场景交互和真实经营验收 |

画面由 C++ 实时构造顶点、线段和文字。所有图形均可直接从代码重建，无需图片生成工具、纹理图集或外部美术文件。Windows 运行目录 `assets/` 包含六份字体、四份字体许可和两份 SDL 许可。Mac 的 `Contents/Resources/assets` 另附框架内置组件的许可。旧版绘图脚本和原画可从 0.2.1 的源码归档或 Git 历史取回。

```powershell
python frontend/tools/validate_assets.py
python frontend/tools/validate_assets.py --runtime build/gui-x64/frontend/Release/assets
```

## 公司名称与旧存档

按 F2，选择「公司更名」。Enter 保存，Esc 取消，留空恢复默认名称。旧界面只按业务编号保存别名，无法确定来自哪个存档。若当前偏好目录有旧的 `simulator_gui.cfg`，可选择「填入旧别名」核对后保存。新名称保存在当前 SQLite 文件中，分支继承创建时的名称，之后独立更改。更名不改变合同的法人或业务编号。旧版 v2 存档可直接打开，第一次成功保存时在事务内添加名称字段；升级后请继续用新版客户端读写。

验收只允许新建测试槽。已有文件不能作为 `--acceptance --save` 目标。界面偏好另存于独立的 `.cfg` 文件。文件超过 128 KiB、含未知配置项或包含无效数值时，应用保留原文件并提示错误。

本交付未使用演示数据。`--demo` 会明确报告本构建没有演示适配器，不会创建或改写存档。
