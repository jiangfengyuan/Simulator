# 编译与平台验收

经营内核和命令行原型使用 C++14。构建需要 CMake 3.20 或更新版本，以及相应的 C++ 编译器。命令从仓库根目录执行。游戏及测试使用本地文件，构建过程不下载任何依赖。

## Windows

当前已在开发机完成 Win32、x64 两套 Release 构建，两个架构均通过内核、存档、从第一周到沙盒分流的 CLI 测试。该批产物使用 VS 2026，定位为现代 Windows 试玩包。[微软工具链支持表](https://learn.microsoft.com/en-us/cpp/overview/supported-platforms-visual-cpp?view=msvc-170)列出了它的目标系统限制。Windows 7、Windows 10 ARM64 与 macOS arm64 仍需单独验证。

在开发机安装 Visual Studio 的「使用 C++ 的桌面开发」工作负载和 CMake。x86 对应 Visual Studio 的 `Win32` 平台。以下两次构建分别生成可执行文件，并在当前电脑运行各自的测试。

```powershell
.\scripts\build-windows.ps1 -Architecture x64
.\scripts\build-windows.ps1 -Architecture Win32
.\build\x64\Release\simulator.exe
```

如果本机的 CMake 默认生成器是 Ninja，请在脚本参数中指定已安装的 Visual Studio 生成器，例如 `-Generator 'Visual Studio 18 2026'`。以下是等价的显式命令，适合在已将 CMake 加入 PATH 的开发者终端中使用。

```powershell
cmake -S . -B build/x64 -G "Visual Studio 18 2026" -A x64
cmake --build build/x64 --config Release --parallel
ctest --test-dir build/x64 -C Release --output-on-failure
```

### Windows 7 x86 与 x64

[Visual Studio 2019 官方兼容性表](https://learn.microsoft.com/en-us/visualstudio/releases/2019/compatibility#visual-studio-2019-support-for-windows-development)将 Windows 7 列为传统桌面应用的可选运行平台。生成候选包时，建议安装相应的 MSVC v142 工具集，保持 Release 静态运行库，并针对两个架构分别编译。项目为 x86 和 x64 限定 Windows API 声明级别 `0x0601`，并指定控制台子系统版本 6.01。链接时使用的工具集、系统库和实际导入函数仍会影响最低可运行版本。以上设置本身不足以证明成品支持 Windows 7。

```powershell
.\scripts\build-windows.ps1 -Architecture Win32 -Toolset v142
.\scripts\build-windows.ps1 -Architecture x64 -Toolset v142
```

在相应开发者命令行用 `dumpbin /headers` 和 `dumpbin /imports` 检查最终 EXE 的架构、子系统版本和依赖，再分别复制 `build/win32-v142/Release` 与 `build/x64-v142/Release` 下的游戏及两个测试 EXE 到目标机的可写目录。使用同架构的干净 Windows 7 环境验证，记录 RTM 或 SP1、系统更新和运行结果。目标机只运行成品，无需安装编译器或 CMake。[微软的运行库分发说明](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files)介绍了工具集与可再发行组件的关系。

### Windows 10 或以上的 ARM64

在开发机安装 MSVC ARM64 编译工具及对应的 Windows SDK，再单独生成原生 ARM64 程序。

```powershell
.\scripts\build-windows.ps1 -Architecture ARM64
```

从 x64 主机交叉编译时脚本跳过执行 ARM64 测试。将 `build/arm64/Release` 下的 `simulator.exe`、`sim_test.exe`、`save_test.exe` 复制到 Windows 10 ARM64 机器的可写目录，分别运行。Windows 10 on Arm 的模拟运行支持 x86，Windows 11 on Arm 还支持 x64；验收原生版本时应始终使用 ARM64 构建产物。[微软的 Windows on Arm 说明](https://learn.microsoft.com/en-us/windows/arm/apps-on-arm-x86-emulation)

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
