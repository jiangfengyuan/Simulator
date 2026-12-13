# 编译与平台验收

当前图形版默认运行「经营世界」。`world_core` 自带离线城市、宏观经济和汇率表，`frontend/business` 自带地图数据。正常编译不依赖城市原稿、网络或 Python 数据处理库。新界面运行 `MimiEnterprise --world-check --output-dir 一个全新目录` 验收，旧界面使用 `--legacy` 或原 `--acceptance` 参数。

CTest 包含首日、连续经营、轮换城市样本和旧版回归。完整城市组合运行构建目录内的 `world_grid_test --all`，所有路线的全年经营运行 `world_campaign_test --year`。参见[测试场景与真人验收条件](world-playtest.md)。

集团内核和两个文字客户端使用 C++14，内置 SQLite 3.55.0 从随附的 C 源码编译。Windows 另有独立的 DirectX 12 设备探测工具。以下命令从仓库根目录执行，游戏与测试均可离线运行。

## Windows 10 与 Windows 11

在开发机安装 Visual Studio 2026 或其 Build Tools，选中「使用 C++ 的桌面开发」、Windows SDK、C++ CMake 工具及目标架构的 MSVC 编译工具。ARM64 构建还需要 MSVC ARM64/ARM64EC 组件中的原生 ARM64 工具。可用 VS Code 打开仓库，在集成终端运行脚本，也可直接使用 Visual Studio。玩家无需安装上述开发工具。

脚本优先查找 VS 2026 随附的 CMake，再尝试 PATH 中的 CMake。[Visual Studio 18 2026 生成器](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html)需要 CMake 4.2 或更高版本。[微软 C++ 目标平台表](https://learn.microsoft.com/en-us/cpp/overview/supported-platforms-visual-cpp?view=msvc-180)列出工具链能生成的目标。项目将全部 Windows 架构的 `WINVER` 和 `_WIN32_WINNT` 设为 `0x0A00`，EXE 控制台子系统版本设为 `10.00`。

| 构建参数 | 应验证的运行环境 |
| --- | --- |
| `Win32` | Windows 10 的 x86 系统，以及 Windows 10/11 x64 上的 32 位应用兼容模式。Windows 11 没有 32 位系统版本。 |
| `x64` | Windows 10 22H2 64 位为最低兼容目标，推荐 Windows 11 64 位。 |
| `ARM64` | 面向 Windows 11 on Arm 的原生程序。Windows 10 on Arm 只做兼容性研究。 |

Windows 10 on Arm 也可以模拟运行 x86 应用。Windows 11 on Arm 另支持 x64 模拟。记录测试结果时，请区分原生与模拟运行。[微软的 Windows 架构说明](https://support.microsoft.com/en-gb/windows/experience/compatibility/32-bit-and-64-bit-windows-frequently-asked-questions?nochrome=true)和[Arm 模拟运行说明](https://learn.microsoft.com/en-us/windows/arm/apps-on-arm-x86-emulation)给出了系统差异。

```powershell
.\scripts\build-windows.ps1 -Architecture x64
.\scripts\build-windows.ps1 -Architecture Win32
.\scripts\build-windows.ps1 -Architecture ARM64
```

脚本按架构分别生成 Release 产物，默认执行经营、存档和完整 CLI 剧情测试。从 x64 主机交叉构建 ARM64 时会跳过执行。如果仅需构建，可传入 `-BuildOnly`。以下是 x64 配置的等价命令。

```powershell
cmake -S . -B build/x64 -G "Visual Studio 18 2026" -A x64
cmake --build build/x64 --config Release --parallel
ctest --test-dir build/x64 -C Release --output-on-failure
.\build\x64\Release\simulator_group.exe
.\build\x64\Release\dx12_probe.exe
.\build\x64\Release\dx12_probe.exe --warp
```

`simulator.exe` 启动可玩的文字原型。`dx12_probe.exe` 默认使用硬件适配器，可加 `--warp` 单独测试软件渲染。探测程序通过 D3D12 命令队列清除一张 4×4 纹理，再读回并核对全部 16 个像素。图形结果受显卡、驱动和运行环境影响，请在目标机器上分别记录硬件和 WARP 的输出及退出码。目前它只验证绘图路径。

使用 VS Code 的 CMake Tools 扩展时，可直接选择仓库的 `win-x64`、`win-x86` 或 `win-arm64` 预设，然后依次配置和构建。命令行也可用 `cmake --preset win-x64`、`cmake --build --preset win-x64`、`ctest --preset win-x64` 完成同一套操作。

有 Python 时，0.4.0 的核心构建包含 13 项 CTest。图形构建增加前端会话测试，覆盖中文更名、旧别名、分支与锁库保护。64 位原生渲染再增加模型和画质策略测试，Windows x64 合计 15 项，Win32 合计 14 项。真实窗口和 GPU 验收需在桌面上单独运行。

在 VS 开发者终端用 `dumpbin /headers` 和 `dumpbin /imports` 检查各 Release 程序的架构、子系统版本及依赖。把对应架构的 `simulator.exe`、`sim_test.exe`、`save_test.exe`、`dx12_probe.exe` 复制到目标机的可写目录，断网运行。记录系统构建号、CPU 架构、显卡驱动以及探测与测试结果后，再声明该组合已验证。

## Apple 芯片 MacBook

使用 Apple 芯片 Mac、Xcode 命令行工具、CMake 3.21 或更高版本和 Python 3.9 或更高版本。以下命令使用单配置生成器，仅生成 arm64 程序。示例将部署目标设为 macOS 11.0，供最低版本验证使用。构建机上的 SDK 和链接器须接受该部署目标。

```sh
cmake --preset mac-arm64
cmake --build --preset mac-arm64 --parallel
ctest --preset mac-arm64 --output-on-failure
lipo -archs build/mac-arm64/simulator
lipo -archs build/mac-arm64/simulator_group
./build/mac-arm64/simulator_group --slot first --start retail
```

`lipo` 应仅输出 `arm64`。最低系统版本仍需用相应 macOS 的 Apple 芯片机器实测。Mac 开发与运行验证可参阅 [Apple 的二进制架构说明](https://developer.apple.com/documentation/apple-silicon/building-a-universal-macos-binary)。

GUI 另用 `mac-arm64-gui` 预设。首次构建需要固定版本的 macOS 框架，详见 [Metal 构建与桌面验收](macos.md)。Python 参与三项跨进程测试，完整核心回归应有 13 项。`first_week_22` 原样使用原始两项报价，并对照 `1918c9e` 的其他 20 个行业实测记录。

## 各平台的最小验收记录

1. 记录系统版本、架构、工具集、配置和测试结果。
2. 在目标机断网，启动 Release 游戏，完成一次经营决策及结算，检查中文输入输出。
3. 保存、退出并重新打开游戏，核对回合和财务数据，再继续经营一次。
4. 运行该架构的 CTest，再运行 `simulator_group --fixtures` 对照 [首周 JSON](../tests/fixtures/first-week.json)。同一槽在不同 CPU 架构上应得到同一份周报。将通过的系统与架构列入发布说明。

## 图形前端

默认构建完全独立于 SDL。首次克隆后，图形构建需先运行 `python scripts/prepare-macos.py --assets-only` 准备字体。此命令也适用于 Windows。使用 `-DSIMULATOR_BUILD_GUI=ON` 会由 `frontend/CMakeLists.txt` 一起构建 `simulator_gui`，链接真实 `group_session`。Windows 指定 Direct3D 12，Apple 芯片 Mac 指定 Metal。SDL3 固定为 3.2.16，SDL_ttf 固定为 3.2.2，中西文字体与许可位于目标目录的 `assets/`。64 位原生设备层单独使用 C++20，Windows 还需要 Windows SDK 的 dxc.exe 编译 HLSL。Windows x86 默认使用轻量 SDL3 绘制路径。原生版可用 `--compat` 临时切回该路径。可选厂商组件与分段计时详见[沙盘渲染](rendering.md)。

```powershell
cmake -S . -B build/gui-x64 -G "Visual Studio 18 2026" -A x64 -DSIMULATOR_BUILD_GUI=ON
cmake --build build/gui-x64 --config Release --parallel
ctest --test-dir build/gui-x64 -C Release --output-on-failure
.\build\gui-x64\frontend\Release\MimiEnterprise.exe --slot main --start retail
.\build\gui-x64\frontend\Release\MimiEnterprise.exe --acceptance --output-dir out/gui-acceptance
```

Windows x64 主机上的图形验收覆盖园区四栋楼、12 个部门、8 座城市、缩放与返回路径、零售与制造首周、跨视图预览与取消、重复确认、资金不足、SQLite 写锁、重启恢复、键盘操作、900×600、150% 文字和长中文公司名。Windows 11 ARM64 原生测试与 WARP 软件渲染验证见[系统配置与实测范围](system-requirements.md#实测范围)。macOS 的 Metal 实测范围见[验收记录](macos.md)。完整命令及固定依赖 SHA-256 见[前端说明](../frontend/README.md)，各架构打包见[分发指南](packaging.md)。

## 本地打包和跨架构对照

安装 Python 的开发机可运行以下辅助脚本。下方两个位置参数保留同机对照用法。跨系统时使用[双向交换协议](macos.md#双向续玩)，每端只执行本平台原生程序。将同一个制造业存档分别交给两种架构继续至第 26 周，逐表对照所有记录，另用 SQLite 写锁验证保存失败不会损坏原档。

```powershell
python tests/compare_builds.py build/x64/Release/simulator_group.exe build/win32/Release/simulator_group.exe
python scripts/package-local.py --x64 build/x64/Release --x86 build/win32/Release --arm64 build/arm64/Release
```

打包脚本只写本地 `out/`，分架构生成玩家包，同时生成独立源码包和 SHA-256 清单。它按输入目录检查 PE 架构，不会上传文件。
