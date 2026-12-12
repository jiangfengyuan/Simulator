# Simulator 0.2.1 原生图形前端

使用 Windows 图形便携包时请完整解压到可写目录，再双击同一目录中的 `simulator_gui.exe`。保留旁边的 DLL 和整个 `assets` 文件夹。已有进度时，在原工作目录运行或用 `--save` 指向原 SQLite 文件。

`simulator_gui` 是 C++14 / SDL3 / SDL_ttf 的本地二维客户端。办公室与经营终端共用一份 `play::Session`、当前公司、订单条款和 `play::Preview`。前端不解析 CLI 文本，也不实现报价或结算规则。

## 构建与启动

从 GitHub 克隆后，先按[依赖说明](../docs/packaging.md#在另一台开发机补齐依赖)准备 SDL、中文字体和运行纹理。首次生成纹理使用 `--runtime-only`，以保留可编辑源稿。

在仓库根目录使用 Visual Studio 2026 C++ 工具、Windows SDK 和 CMake 4.2+：

```powershell
cmake -S . -B build/gui-x64 -G "Visual Studio 18 2026" -A x64 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-x64 --config Release --parallel
ctest --test-dir build/gui-x64 -C Release --output-on-failure
.\build\gui-x64\frontend\Release\simulator_gui.exe --slot main --start retail
```

已有 `gui-main.sqlite3` 时会直接恢复，`--start` 不覆盖已有存档。制造业使用独立槽：

```powershell
.\build\gui-x64\frontend\Release\simulator_gui.exe --slot factory --start manufacturing
```

其他 Windows 架构：

```powershell
cmake -S . -B build/gui-win32 -G "Visual Studio 18 2026" -A Win32 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-win32 --config Release --parallel
cmake -S . -B build/gui-arm64 -G "Visual Studio 18 2026" -A ARM64 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-arm64 --config Release --parallel
```

Apple 芯片 macOS 需要先在本地安装完全一致的 SDL 版本，再传入包目录；程序指定 Metal 和 arm64：

```sh
cmake -S . -B build/gui-mac-arm64 -G "Unix Makefiles" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DSIMULATOR_BUILD_GUI=ON \
  -DSIMULATOR_SDL3_ROOT=/opt/homebrew/lib/cmake/SDL3 \
  -DSIMULATOR_SDL3_TTF_ROOT=/opt/homebrew/lib/cmake/SDL3_ttf
cmake --build build/gui-mac-arm64 --parallel
./build/gui-mac-arm64/frontend/simulator_gui --slot main --start retail
```

`SIMULATOR_BUILD_GUI` 默认关闭，原 CLI、SQLite 和 CTest 不需要 SDL。构建后目标目录包含 `assets/`、`SDL3.dll` 与 `SDL3_ttf.dll`，可从该目录离线启动。运行时不访问网络、远程字体、账号或浏览器服务。

在解压后的便携目录中启动零售样例。

```powershell
.\simulator_gui.exe --slot main --start retail
```

`out/Simulator-0.2.1-SHA256SUMS.txt` 记录本次各 ZIP 的 SHA-256。未带版本号的便携样例及清单保留为最初交接时的版本。

## 固定依赖

| 组件 | 版本 | 来源 | SHA-256 |
| --- | --- | --- | --- |
| SDL3 VC 开发包 | 3.2.16 | `libsdl-org/SDL` `release-3.2.16` | `05c63e401c388cf3cc822d57d28753301428895677b495a43c2e9ac5f0fa84ff` |
| SDL3_ttf VC 开发包 | 3.2.2 | `libsdl-org/SDL_ttf` `release-3.2.2` | `67805c5babfc49ca0c56882dc9b8cabbcdd1e6f9edde10ddac91ddb38f3afb8c` |
| Noto Sans CJK SC Regular | 官方 OTF | `notofonts/noto-cjk` `Sans/OTF/SimplifiedChinese` | `2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b` |
| SQLite | 3.55.0 | 项目原有 `third_party/sqlite` | 见原项目 |

SDL 使用 zlib 许可；Noto 字体使用 SIL Open Font License 1.1。许可随 `assets/` 分发。CMake 对 SDL 与 SDL_ttf 都使用精确版本检查。

## 操作

- 鼠标点击物件或按钮；`Tab` / `Shift+Tab` 移动可见焦点，`Enter` 激活。
- `F1` 办公室，`F2` 终端，`F3` 经理，`F4` 集团，`F5` 周报，`F6` 沙盒。
- `Alt+S` 普通单预览，`Alt+R` 加急单预览。
- `Alt+C` 确认预览，`Alt+X` 取消，`Alt+Q` 重新报价。
- `F9` 打开“结算本周”确认框；只有确认该框才调用 `settleWeek`。
- `F10` 在 100% / 150% 文字间切换，`F11` 保存当前画面。
- `PageUp` / `PageDown` 或滚轮滚动内容；窄窗口与放大文字可滚动到全部操作。

订单条款可直接输入。公司名称可在终端重命名，长名称使用单行裁剪，合同、日志和账单仍显示稳定业务编号。

## 真实验收

```powershell
.\build\gui-x64\frontend\Release\simulator_gui.exe --acceptance --output-dir out/gui-acceptance
```

验收入口驱动同一个窗口与按钮逻辑，创建独立的真实 SQLite 槽，并用 SQLite 独占写锁制造保存失败。它不是演示适配器，不使用固定经营状态，也不读写玩家槽。结果写入 `out/gui-acceptance/acceptance.txt`，截图写入同一目录。x86 对应目录为 `out/gui-acceptance-x86/`。

另用两个独立进程验证了退出恢复：第一个进程以 `--acceptance-limit 5 --save out/restart-check.sqlite3` 完成首周后退出，第二个进程以 `--expect-week 2 --expect-cash 125080 --quit-after-frames 5` 打开同一文件，实际输出 `Resume check: week=2 cash=125080`。

已验证：

- 零售：120,000 → 签后 112,400 → 第一周末 125,080；第一周实际尾款 15,080。
- 制造：120,000 → 签后 105,000 → 第一周末 100,700；第一、二周无尾款，第三周实际尾款 25,608。
- 办公室预览、终端确认、手动结算；跨视图取消、重复确认、资金不足、锁库保存失败、重开恢复。
- 纯键盘合同流程、900×600、150% 文字、长中文公司名。
- 仅授权零售补货、经理审批和实际日志；自建公司、并入预览、同周分支对照。
- Windows 11 x64 主机上，x64 与 x86 图形构建均通过全部 10 项 CTest。独立窗口验收使用 Direct3D 12。
- `build/no-gui-check` 在 `SIMULATOR_BUILD_GUI=OFF` 下通过全部 9 项 CTest。
- ARM64 已编译并核对 PE 架构 `0xaa64`，未在 ARM64 系统试玩。macOS arm64 / Metal 未验证。

## 实现与资源

| 文件 | 职责 |
| --- | --- |
| `frontend/CMakeLists.txt` | `simulator_gui`、精确依赖、资源及 DLL 复制 |
| `frontend/game.*` | 会话、共享预览、提交/结算边界、本地视图偏好 |
| `frontend/app.*` | 原生窗口、双视图、订单、输入、焦点和对话框 |
| `frontend/pages.cpp` | 经理、集团、周报、挑战与沙盒 |
| `frontend/renderer.*` | 中文文字、纹理、焦点绘制、滚动和截图 |
| `frontend/acceptance.cpp` | 真实经营及异常验收 |
| `frontend/tools/make_art.py` | 原创 SVG 与 BMP 的可重复生成器，无第三方 Python 依赖 |
| `frontend/tools/validate_assets.py` | BMP、SVG、字体和许可完整性检查 |
| `frontend/assets/source/` | 22 个图标、两张办公室、三张插画的可编辑 SVG |
| `frontend/assets/*.bmp` | 程序实际加载的图集与场景纹理 |
| `frontend/assets/MANIFEST.txt` | 尺寸、透明、缩放和导出清单 |

```powershell
python frontend/tools/make_art.py
python frontend/tools/validate_assets.py
```

所有告警均有 `[!]`、文字或形状，不依赖颜色。草案只出现在预览中，生效合同进入订单表；预计期末与实际期末分列。

## 公司名称与旧存档

按 F2，选择「公司更名」。Enter 保存，Esc 取消，留空恢复默认名称。旧界面只按业务编号保存别名，无法确定来自哪个存档。若当前工作目录有旧的 `simulator_gui.cfg`，可选择「填入旧别名」核对后保存。新名称保存在当前 SQLite 文件中，分支继承创建时的名称，之后独立更改。更名不改变合同的法人或业务编号。旧版 v2 存档可直接打开，第一次成功保存时在事务内添加名称字段；升级后请继续用新版客户端读写。

验收只允许新建测试槽。已有文件不能作为 `--acceptance --save` 目标。界面偏好另存于独立的 `.cfg` 文件。

本交付未使用演示数据。`--demo` 会明确报告本构建没有演示适配器，不会创建或改写存档。
