# 编译与平台验收

经营内核和命令行原型使用 C++14。Windows 另有独立的 DirectX 12 设备探测工具。以下命令从仓库根目录执行，游戏与测试均可离线运行。

## Windows 10 与 Windows 11

在开发机安装 Visual Studio 2026 或其 Build Tools，选中「使用 C++ 的桌面开发」、Windows SDK、C++ CMake 工具及目标架构的 MSVC 编译工具。ARM64 构建还需要 MSVC ARM64/ARM64EC 组件中的原生 ARM64 工具。可用 VS Code 打开仓库，在集成终端运行脚本，也可直接使用 Visual Studio。玩家无需安装上述开发工具。

脚本优先查找 VS 2026 随附的 CMake，再尝试 PATH 中的 CMake。[Visual Studio 18 2026 生成器](https://cmake.org/cmake/help/latest/generator/Visual%20Studio%2018%202026.html)需要 CMake 4.2 或更高版本。[微软 C++ 目标平台表](https://learn.microsoft.com/en-us/cpp/overview/supported-platforms-visual-cpp?view=msvc-180)列出工具链能生成的目标。项目将全部 Windows 架构的 `WINVER` 和 `_WIN32_WINNT` 设为 `0x0A00`，EXE 控制台子系统版本设为 `10.00`。

| 构建参数 | 应验证的运行环境 |
| --- | --- |
| `Win32` | Windows 10 的 x86 系统，以及 Windows 10/11 x64 上的 32 位应用兼容模式。Windows 11 没有 32 位系统版本。 |
| `x64` | Windows 10/11 x64 系统上的原生程序。 |
| `ARM64` | Windows 10/11 on Arm 上的原生程序。最低可用的 Windows 10 ARM64 系统构建号、显卡和驱动组合须在目标机验证。 |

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
.\build\x64\Release\simulator.exe
.\build\x64\Release\dx12_probe.exe
.\build\x64\Release\dx12_probe.exe --warp
```

`simulator.exe` 启动可玩的文字原型。`dx12_probe.exe` 默认使用硬件适配器，可加 `--warp` 单独测试软件渲染。探测程序通过 D3D12 命令队列清除一张 4×4 纹理，再读回并核对全部 16 个像素。图形结果受显卡、驱动和运行环境影响，请在目标机器上分别记录硬件和 WARP 的输出及退出码。目前它只验证绘图路径。

使用 VS Code 的 CMake Tools 扩展时，可直接选择仓库的 `win-x64`、`win-x86` 或 `win-arm64` 预设，然后依次配置和构建。命令行也可用 `cmake --preset win-x64`、`cmake --build --preset win-x64`、`ctest --preset win-x64` 完成同一套操作。

已在一台 x64 Windows 开发机上分别编译并运行 x86 和 x64 的 Release 版本。两者均通过三项 CTest，并在 NVIDIA RTX 5070 Ti Laptop GPU 与 WARP 上通过像素读回验证。当前开发机未安装 ARM64 编译工具，Windows 10、Windows ARM64 和 Apple 芯片 Mac 尚无本轮实测记录。

在 VS 开发者终端用 `dumpbin /headers` 和 `dumpbin /imports` 检查各 Release 程序的架构、子系统版本及依赖。把对应架构的 `simulator.exe`、`sim_test.exe`、`save_test.exe`、`dx12_probe.exe` 复制到目标机的可写目录，断网运行。记录系统构建号、CPU 架构、显卡驱动以及探测与测试结果后，再声明该组合已验证。

## Apple 芯片 MacBook

使用 Apple 芯片 Mac、Xcode 命令行工具和 CMake。以下命令使用单配置生成器，仅生成 arm64 程序。示例将部署目标设为 macOS 11.0，供最低版本验证使用。构建机上的 SDK 和链接器须接受该部署目标。

```sh
cmake -S . -B build/mac-arm64 -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build/mac-arm64 --parallel
ctest --test-dir build/mac-arm64 --output-on-failure
lipo -archs build/mac-arm64/simulator
./build/mac-arm64/simulator
```

`lipo` 应仅输出 `arm64`。最低系统版本仍需用相应 macOS 的 Apple 芯片机器实测。Mac 开发与运行验证可参阅 [Apple 的二进制架构说明](https://developer.apple.com/documentation/apple-silicon/building-a-universal-macos-binary)。

## 各平台的最小验收记录

1. 记录系统版本、架构、工具集、配置和测试结果。
2. 在目标机断网，启动 Release 游戏，完成一次经营决策及结算，检查中文输入输出。
3. 保存、退出并重新打开游戏，核对回合和财务数据，再继续经营一次。
4. 运行同架构的两组测试，核对退出码均为零。将通过的系统与架构列入发布说明。
