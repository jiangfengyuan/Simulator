# Apple 芯片 Mac 的构建、试玩与恢复

MimiEnterprise 0.4.0 使用 C++14 经营内核、内置 SQLite、SDL 3.2.16 和 SDL_ttf 3.2.2。原生 Metal 层单独使用 Objective-C++20。MetalFX 按系统和设备支持情况启用，`--compat` 可切换至 SDL3 的 Metal 二维路径。工程版本来自根目录 `CMakeLists.txt`，应用标识是 `com.jiangfengyuan.Simulator`。`11.0` 是本次 Mach-O 的部署目标。支持范围只按实际系统和设备记录。

## 开发构建

在 Apple 芯片 Mac 原生终端中使用 Xcode 命令行工具、CMake 3.21+、原生 Python 3.9+。命令从含 `CMakePresets.json` 的源码根目录执行。

```sh
sw_vers
uname -m
xcrun clang --version
xcrun --show-sdk-version
cmake --version
cmake --preset mac-arm64
cmake --build --preset mac-arm64 --parallel
ctest --preset mac-arm64 --output-on-failure
lipo -archs build/mac-arm64/simulator
lipo -archs build/mac-arm64/simulator_group
python3 tests/macos_publish.py build/mac-arm64

python3 scripts/prepare-macos.py
python3 frontend/tools/validate_assets.py
cmake --preset mac-arm64-gui
cmake --build --preset mac-arm64-gui --parallel
ctest --preset mac-arm64-gui --output-on-failure
app=build/mac-arm64-gui/frontend/MimiEnterprise.app
python3 scripts/package-macos.py verify "$app"
open "$app"
```

初次准备下载 [SDL3](https://github.com/libsdl-org/SDL/releases/tag/release-3.2.16)、[SDL3_ttf](https://github.com/libsdl-org/SDL_ttf/releases/tag/release-3.2.2) 官方 DMG 和缺失的中西文字体。框架版本和 SHA-256 固定在 `scripts/prepare-macos.py`，六份 OTF 和四份 OFL 的版本、来源与 SHA-256 见[字体清单](../frontend/fonts.json)。脚本只读挂载 DMG，校验 macOS、版本与切片，将框架放到 `build/deps/macos`。项目不会全局安装依赖。场景由代码实时绘制，应用附带字体、OFL、SDL 许可及框架静态组件声明。

离线重建可把已验证的 `build/deps/downloads` 带到另一台 Mac，运行 `python3 scripts/prepare-macos.py --cache "$cache" --offline`。自备框架时在**新构建目录**配置 `-DSIMULATOR_FRAMEWORK_DIR="$frameworks"`，该目录须包含两份同版 `.framework`。不要在已有缓存里混用架构或平台。正常玩游戏只需完整的应用包。

`tests/macos_publish.py` 通过 `sandbox-exec` 仅禁止创建指定的最终文件名，允许同目录临时文件写入，单独检查经典档和集团档发布硬链接失败时的退出码、原档及清理结果。

## 进度与恢复

Finder 中打开「前往 → 前往文件夹」，输入 `~/Library/Application Support/Jiangfengyuan/Simulator`。GUI 用 [SDL_GetBasePath](https://wiki.libsdl.org/SDL3/SDL_GetBasePath) 读取包内 `Contents/Resources/assets`，用 [SDL_GetPrefPath](https://wiki.libsdl.org/SDL3/SDL_GetPrefPath) 获取用户目录。初始化失败会提示，不会在 Finder 工作目录另建一份存档。

- 当前源码默认使用经营世界，进度存入 `Worlds/world-<槽名>.sqlite3`。在主菜单可以新建或继续经营。随包的 `Contents/Resources/docs` 包含[试玩手册](world-guide.md)及数据许可。用 `--world-check --output-dir 新目录` 单独验收新界面。`tests/compare_builds.py` 同时交换营业中的新世界和周结算版制造业进度。
- 加 `--legacy` 进入原周结算模式，使用 `gui-<槽名>.sqlite3` 保存进度和分支。`simulator_gui.cfg` 记录显示偏好及最近槽。手动截图在 `Screenshots`，默认旧版验收数据在独立的 `Acceptance` 子目录。以下导入操作仅用于原周结算模式。
- `--save` 指定已有文件或新游戏目标。列表、分支与对照跟随指定文件所在目录。`--preferences` 指定独立的 `.cfg`，`--output-dir` 指定截图及验收目录。Windows 图形版和两个平台的命令行客户端沿用原工作目录约定。
- 交换或升级前，关闭所有读写该存档的窗口，备份整个数据目录。若有 `-journal`、`-shm`、`-wal` 等文件，保留它们与主库，先用原客户端在副本上恢复并正常退出。不要删除日志或只传主文件。
- 在「读取存档 → 导入副本…」选择已关闭的集团档或经典 `.sav`。也可执行 `"$app/Contents/MacOS/MimiEnterprise" --import "$old" --slot migrated`，槽名须未使用。源文件只读，集团分支保留原来的来源。不要用 `--save` 直接试玩唯一的旧档。

备份工具处理指定目录顶层的 `.sav`、`.sqlite3`、`.sqlite`、`.db`、`.cfg` 和 `Worlds/world-*.sqlite3`。截图及其他子目录另行保存。每次使用新的目标目录。工具会检查经典档 CRC、世界快照指纹、SQLite 标识、完整性、外键及逐文件 SHA-256，并拒绝同名目录、残留日志、文件变化和不完整备份。

```sh
data="$HOME/Library/Application Support/Jiangfengyuan/Simulator"
work="$(mktemp -d "$HOME/Simulator-backup.XXXXXX")"
python3 scripts/save-backup.py create "$data" --output "$work/before"
python3 scripts/save-backup.py verify "$work/before"
python3 scripts/save-backup.py restore "$work/before" --output "$work/restored"
```

保留 `before` 与旧客户端。用旧版打开 `restored` 中的副本确认周次、现金和分支，或在新版从副本导入新槽。需要回退整套进度时先退出所有进程，保留当前数据目录的另一个独立备份，核对恢复副本后再切换目录。不要将恢复目录合并到正在使用的目录中。

## 双向续玩

在两端构建同一提交。可用 `simulator_group --build-info` 核对版本、提交、核心源码摘要和架构。完整 [CI](../.github/workflows/native.yml) 在本机架构检查后，分两个方向各传一份专用已关闭数据库、描述文件和有序 JSON，只保留一天。下列步骤同样适用于两台独立主机。

1. 来源端将 `cli` 设为 Mac 的 `build/mac-arm64/simulator_group` 或 Windows 的 `build/x64/Release/simulator_group.exe`。下例为 sh 或 Git Bash，Windows 用 `python` 替换 `python3`。
   ```sh
   python3 tests/compare_builds.py generate --exe "$cli" --out exchange/seed
   python3 tests/compare_builds.py resume --exe "$cli" --seed exchange/seed --out reference
   python3 tests/compare_builds.py export --run reference --out exchange/reference.json
   ```
2. 将 `exchange` 目录复制到接收端，`cli` 改为接收端本机构建的路径。
   ```sh
   python3 tests/compare_builds.py resume --exe "$cli" --seed exchange/seed --out received
   python3 tests/compare_builds.py export --run received --out actual.json
   python3 tests/compare_builds.py compare --expected exchange/reference.json --actual actual.json --require-cross
   ```
3. 对调来源和接收端，用新目录重复。每端分别验证写锁下的确认和结算、待确认方案、制造业尾款及 26 周后 12 张表的有序字段。首次不符输出两端构建信息、周次、表、主键、字段及差异值。同机两路径比较仅适用于带 `--build-info` 的同版客户端，不能替代双向结果。

## 打包与签名

- **A · 开发构建**。上方生成 `MimiEnterprise.app`。本地 ad hoc 签名验证包完整性。
- **B · 受控内部测试**。以下命令输出源码 ZIP、应用 ZIP 与 SHA-256。用 `ditto` 解压应用保留权限和 Framework 链接。确认「应用程序」中没有待保留的同名版本后再移动应用。下载到其他 Mac 时 Gatekeeper 可能阻止 ad hoc 包启动。保留系统安全设置。
- **C · 公开发行**。仅在另行授权、验收完成且持有 Developer ID Application 和钥匙串公证配置后执行。任何存档差异、依赖缺失或关键测试失败均应阻止候选版分发。

```sh
python3 scripts/package-macos.py package "$app" --output-dir out
python3 scripts/package-local.py --output-dir out
(cd out && shasum -a 256 -c *.zip.sha256 && shasum -a 256 -c *-SHA256SUMS.txt)
cache="$PWD/build/deps/downloads"
src="$(mktemp -d)"
ditto -x -k out/*-source.zip "$src"
(cd "$src" && python3 scripts/prepare-macos.py --offline --cache "$cache" &&
 cmake --preset mac-arm64-gui && cmake --build --preset mac-arm64-gui --parallel &&
 ctest --preset mac-arm64-gui --output-on-failure)
```

打包器逐个读取主程序和两个框架的 `otool -L` 与加载命令、架构和最低系统版本。框架从 `@executable_path/../Frameworks` 解析，禁止开发机路径和包外链接。脚本实际解压 ZIP，对照内容、权限和符号链接，再以最小 PATH 运行 `--help` 和验证签名。源码 ZIP 以输入白名单生成，干净的 Git 构建带 `SOURCE_REVISION.txt`。源码包不含已编译的 SDL。

按 [Apple 公证说明](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution) 预先配置本机钥匙串。**仅在获得公开提交授权后**，使用 `python3 scripts/package-macos.py notarize "$app" --identity "$DEVELOPER_ID_APPLICATION" --keychain-profile "$NOTARY_PROFILE" --confirm-public-submission --output-dir out/public`。脚本在副本上先签框架再签应用，开启强化运行时与安全时间戳，等待 `notarytool` 获批，再[附加票据](https://developer.apple.com/documentation/security/customizing-the-notarization-workflow)、重打 ZIP、验证票据与 Gatekeeper、输出摘要。还须在第二台 Mac 保留下载来源标记，断网首次启动并恢复进度。

## 桌面复验

在已解锁的原生图形桌面中运行，每次用新的输出目录。

```sh
root="$(mktemp -d)"
exe="$app/Contents/MacOS/MimiEnterprise"
"$exe" --acceptance --output-dir "$root/acceptance"
python3 tests/macos_desktop.py out/*-internal-adhoc.zip --graphics --output-dir "$root/offline"
"$exe" --benchmark --output-dir "$root/performance" --sample-seconds 300
```

`tests/macos_desktop.py` 仅用于可信本地构建。它使用 `sandbox-exec` 禁止进程联网和写入应用包或真实玩家目录，另建模拟 HOME、工作目录和应用副本。可附加 `--previous-classic` 和 `--previous-group` 指向旧版本机客户端，自动生成升级前测试档并验证回退。旧系统或无沙盒工具时需另做断网实测。

- `--graphics` 运行三维沙盘、三种画质策略和设备支持的重建器，校验 Metal 后端、帧计数和截图像素。构建期间 `metal_shaders` 测试会尝试编译两种着色器。缺少 Metal 编译工具时会明确跳过。
- 可选 `--windows-seed exchange/seed` 需要 Windows 原生程序由上述双向流程生成的测试目录。GUI 会导入新槽、重开，再逐表检查 12 张表和源档摘要。
- 可选 `--applications` 额外在 `/Applications` 下新建临时子目录并通过 LaunchServices 启动两次，检查资源、用户路径、进度及签名，结束后清理临时副本。需要该目录写权限。LaunchServices 测试使用独立模拟 HOME，与之前沙盒断网测试分开。保留 Finder 双击的人工验收。

性能程序生成专用 108 周档，依次记录办公室、世界地图及长周报的帧间隔 P95、绘制到提交的耗时 P95、CPU 时间占单核的百分比、常驻内存与最小化后的绘制频率，另切换 24 次并回看首周。静态页面等待事件时，帧间隔包含空闲等待。窗口状态不符会返回失败。`performance-incomplete.csv` 只供诊断。

## 0.3 版的历史记录

以下数据来自旧版的 SDL3 Metal 绘制路径。0.4 原生 Metal、光追和 MetalFX 需按上面的命令重新验收。

2026-12-12 在 macOS 27.3、Apple Clang 21、SDK 27.2、CMake 3.28.2 和 2× 屏上验证了 arm64、Metal、中文渲染、900×600 逻辑窗口、100% 与 150% 文字、重复结算保护、独立窗口过期操作和应用替换。输入法组合、光标位置、焦点及快捷键由 SDL 事件驱动，复制粘贴使用隔离剪贴板。还需手测系统拼音候选窗、剪贴板、触控板、外接屏拖动、睡眠唤醒和 Finder 双击。锁屏桌面没有完成最小化测试。macOS 15.8.3 的原生 CI 验证了构建与无窗口回归，未据此推断 Metal 实机表现。

在本机锁屏会话中，优化前后各做了一轮 Metal 采样，每轮每个场景持续 5 分钟。表中为静态页面等待优化后的诊断数据，窗口 1280×720、输出 2560×1440、文字 100%。受会话状态影响，需在解锁的前台重测完整基线。

| 场景 | 帧间隔 P95（ms） | 绘制到提交 P95（ms） | 空闲 CPU（单核） | 常驻内存峰值（MiB） |
| --- | ---: | ---: | ---: | ---: |
| 办公桌 | 20.117 | 6.007 | 39.715% | 164.250 |
| 世界地图 | 20.172 | 6.029 | 41.174% | 166.250 |
| 长周报 | 301.562 | 3.498 | 1.903% | 184.953 |

初次采样时长周报空闲 CPU 为单核的 15.546%。等待优化后，静态周报会在事件到达或等待结束时重绘。两次采样均完成 24 次场景切换，能在第 108 周结算并重启后回看首周。最小化请求均未得到系统确认，不能用隐藏窗口的停绘结果代替。
