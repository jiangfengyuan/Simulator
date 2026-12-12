# 本地打包与离线交付

源码和 Windows 包使用 `scripts/package-local.py`。它从根 `CMakeLists.txt` 的 `project(Simulator VERSION ...)` 读取版本，打包已有的程序和当前源码。默认输出到 `out/`。用 `--output-dir` 可以在独立目录试包；一次命令生成的所有 ZIP 共用一份同版本 SHA-256 清单。

macOS 应用另用 `scripts/package-macos.py`，通过 `ditto` 保留可执行权限和框架符号链接。操作与公证条件见 [macOS 打包](macos.md#打包与签名)。

## 给玩家的包

- `MimiEnterprise-<版本>-macos-arm64-internal-adhoc.zip` 用于本机与受控测试。包内是 `MimiEnterprise.app`，配套的 `.zip.sha256` 单独核验。
- `MimiEnterprise-<版本>-gui-windows-<架构>.zip` 适合图形试玩。完整解压到可写目录，在那里启动 `MimiEnterprise.exe`。将 `assets/`、`SDL3.dll`、`SDL3_ttf.dll` 保留在程序旁。运行资源只有中文字体与三份许可。办公室、地图和图标由程序实时绘制。
- `MimiEnterprise-<版本>-windows-<架构>.zip` 提供 `simulator_group.exe`、`simulator.exe`、`dx12_probe.exe`，分别用于集团版、经典版和 DirectX 12 检测。
- `MimiEnterprise-<版本>-source.zip` 可复制到开发用的 MacBook。内含 CLI 和 GUI 源码、测试、项目脚本、场景绘制代码、Noto 中文字体及完整 OFL，另含内置的 SQLite C 源码及说明。源包中保留仓库的相对路径，Windows 的已编译 SDK 单独保存在开发机。

发布用构建请保持 `MIMI_VENDOR_SDK_ROOT` 为空。标准 ZIP 排除 `vendor/` 和开发机的 SDK，内置时域重建和设备支持的光追仍可用。仅供本机测试的增强构建见[渲染说明](rendering.md)。

下面的命令从三套已有的 GUI 构建取 Release 程序，同时生成六个 Windows 包和一个源码包。Windows CLI 的三个参数要求指向含三个 EXE 的目录。GUI 的参数可以指向 CMake 构建目录、含 GUI 程序的 Release 目录，或含 `bin/MimiEnterprise.exe` 的 CMake 安装目录。

```powershell
python scripts/package-local.py --output-dir build/packages --x64 build/gui-x64/Release --x86 build/gui-win32/Release --arm64 build/gui-arm64/Release --gui-x64 build/gui-x64 --gui-x86 build/gui-win32 --gui-arm64 build/gui-arm64
```

只需要源码包时，执行 `python scripts/package-local.py --output-dir build/source-only`。只需要某个架构的图形包时，可仅再传入相应的 `--gui-x64`、`--gui-x86` 或 `--gui-arm64` 参数，输出包含源码包和该图形包。包内文件顺序与 ZIP 时间戳固定。脚本回读校验 ZIP、检查各 Windows 程序和 DLL 的 PE 架构、核对指定版本的 SDL DLL，并检查随程序部署的资源与当前源码一致。最终清单的摘要可用 PowerShell 的 `Get-FileHash -Algorithm SHA256` 或 macOS 的 `shasum -a 256` 复核。

## 在另一台开发机补齐依赖

当前版本的场景代码和许可随 GitHub 仓库提供。首次克隆后，从[官方字体仓库](https://github.com/notofonts/noto-cjk/blob/main/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf)下载原始 OTF，或从本地源码 ZIP 复制到 `frontend/assets/NotoSansCJKsc-Regular.otf`。在仓库根目录执行以下命令，核对字体 SHA-256 和许可。macOS 可将 `python` 换为 `python3`。本地源码 ZIP 已包含这些资源，可直接校验。

```sh
python frontend/tools/validate_assets.py
```

构建后可用 `python frontend/tools/validate_assets.py --runtime build/gui-x64/frontend/Release/assets` 检查部署目录是否仅有字体和三份许可。旧版构建目录可能留有图片，建议为园区版另建构建目录。构建文字版无需准备字体。

GUI 使用 SDL 3.2.16 和 SDL_ttf 3.2.2。Windows 开发机的 `third_party/` 中保存了两个 VC 开发包。这些包包含各自的头文件、CMake 配置及 x86、x64、ARM64 三套库。以下摘要对应当前留存的输入文件。

| 本地文件 | SHA-256 |
| --- | --- |
| `third_party/SDL3-devel-3.2.16-VC.zip` | `05c63e401c388cf3cc822d57d28753301428895677b495a43c2e9ac5f0fa84ff` |
| `third_party/SDL3_ttf-devel-3.2.2-VC.zip` | `67805c5babfc49ca0c56882dc9b8cabbcdd1e6f9edde10ddac91ddb38f3afb8c` |
| `frontend/assets/NotoSansCJKsc-Regular.otf` | `2c76254f6fc379fddfce0a7e84fb5385bb135d3e399294f6eeb6680d0365b74b` |
| `frontend/assets/NotoSansSC-OFL.txt`（随附原文件） | `1c05c68c34f9708415aada51f17e1b0092d2cea709bf4a94cd38114f9e73d7d9` |

另一台 Windows 开发机可把两个经过核对的 ZIP 复制到项目的 `third_party/`，解压命令如下。

```powershell
Expand-Archive -LiteralPath third_party/SDL3-devel-3.2.16-VC.zip -DestinationPath third_party
Expand-Archive -LiteralPath third_party/SDL3_ttf-devel-3.2.2-VC.zip -DestinationPath third_party
```

解压后应分别出现 `third_party/SDL3-3.2.16/cmake/SDL3Config.cmake` 和 `third_party/SDL3_ttf-3.2.2/cmake/SDL3_ttfConfig.cmake`。SDL 发布版本的来源见 [SDL 3.2.16](https://github.com/libsdl-org/SDL/releases/tag/release-3.2.16) 和 [SDL_ttf 3.2.2](https://github.com/libsdl-org/SDL_ttf/releases/tag/release-3.2.2)。

Mac 可使用源码包内的字体和场景绘制代码。用 `python3 scripts/prepare-macos.py` 校验并提取固定版本的 macOS 框架。自备开发包时将 `SIMULATOR_FRAMEWORK_DIR` 指向含两个 `.framework` 目录的父目录。CLI 构建使用源码包中的 SQLite，SQLite 的来源和校验值见[SQLite 说明](../third_party/sqlite/README.md)。

若字体或 OFL 在工作副本中缺失，可以从完好的源码包恢复 `frontend/assets/` 中相应文件，以下命令使用开发机留存的原件。

```powershell
Copy-Item -LiteralPath third_party/NotoSansCJKsc-Regular.otf -Destination frontend/assets/NotoSansCJKsc-Regular.otf
Copy-Item -LiteralPath third_party/NotoSansSC-OFL.txt -Destination frontend/assets/NotoSansSC-OFL.txt
Get-FileHash -Algorithm SHA256 -LiteralPath frontend/assets/NotoSansCJKsc-Regular.otf,frontend/assets/NotoSansSC-OFL.txt
```
