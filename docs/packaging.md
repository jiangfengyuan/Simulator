# 本地打包与离线交付

经营世界仍为开发预览。源码包必须包含 `src/world` 和 `frontend/business` 下的 C++ 源码、头文件及四份 `.inc` 数据。Windows 程序压缩包在 `docs`、macOS 应用在 `Contents/Resources/docs` 提供试玩指南、[数据署名与许可](world-sources.md)、MPD 书目和验收方案。Windows 图形包在 `third_party/SDL3_ttf/licenses` 另附字体渲染库所用组件的许可。地名原稿、数据源缓存、验收截图和个人存档都不进入玩家包。正式发行前还需完成[真人试玩](world-playtest.md)。

源码和 Windows 包使用 `scripts/package-local.py`。它从根 `CMakeLists.txt` 的 `project(Simulator VERSION ...)` 读取版本，打包已有的程序和当前源码。默认输出到 `out/`。用 `--output-dir` 可以在独立目录试包；一次命令生成的所有 ZIP 共用一份同版本 SHA-256 清单。

macOS 应用另用 `scripts/package-macos.py`，通过 `ditto` 保留可执行权限和框架符号链接。操作与公证条件见 [macOS 打包](macos.md#打包与签名)。

## 给玩家的包

- `MimiEnterprise-<版本>-macos-arm64-internal-adhoc.zip` 用于本机与受控测试。包内是 `MimiEnterprise.app`，配套的 `.zip.sha256` 单独核验。
- `MimiEnterprise-<版本>-gui-windows-<架构>.zip` 适合图形试玩。完整解压到可写目录，在那里启动 `MimiEnterprise.exe`。将 `assets/`、`SDL3.dll`、`SDL3_ttf.dll` 保留在程序旁。运行资源含六份 OTF、四份字体许可和两份 SDL 许可。办公室、地图和图标由程序实时绘制。
- `MimiEnterprise-<版本>-windows-<架构>.zip` 提供 `simulator_group.exe`、`simulator.exe`、`dx12_probe.exe`，分别用于集团版、经典版和 DirectX 12 检测。
- `MimiEnterprise-<版本>-source.zip` 可复制到开发用的 MacBook。内含 CLI 和 GUI 源码、测试、项目脚本、场景绘制代码、中西文字体及完整 OFL，另含内置的 SQLite C 源码及说明。源包中保留仓库的相对路径，Windows 的已编译 SDK 单独保存在开发机。

发布用构建请保持 `MIMI_VENDOR_SDK_ROOT` 为空。标准 ZIP 排除 `vendor/` 和开发机的 SDK，内置时域重建和设备支持的光追仍可用。仅供本机测试的增强构建见[渲染说明](rendering.md)。

下面的命令从三套已有的 GUI 构建取 Release 程序，同时生成六个 Windows 包和一个源码包。Windows CLI 的三个参数要求指向含三个 EXE 的目录。GUI 的参数可以指向 CMake 构建目录、含 GUI 程序的 Release 目录，或含 `bin/MimiEnterprise.exe` 的 CMake 安装目录。

```powershell
python scripts/package-local.py --output-dir build/packages --x64 build/gui-x64/Release --x86 build/gui-win32/Release --arm64 build/gui-arm64/Release --gui-x64 build/gui-x64 --gui-x86 build/gui-win32 --gui-arm64 build/gui-arm64
```

只需要源码包时，执行 `python scripts/package-local.py --output-dir build/source-only`。只需要某个架构的图形包时，可仅再传入相应的 `--gui-x64`、`--gui-x86` 或 `--gui-arm64` 参数，输出包含源码包和该图形包。包内文件顺序与 ZIP 时间戳固定。脚本回读校验 ZIP、检查各 Windows 程序和 DLL 的 PE 架构、核对指定版本的 SDL DLL，并检查随程序部署的资源与当前源码一致。最终清单的摘要可用 PowerShell 的 `Get-FileHash -Algorithm SHA256` 或 macOS 的 `shasum -a 256` 复核。

## 在另一台开发机补齐依赖

字体和 SDL 不需要全局安装。首次克隆仓库后，在根目录运行以下命令下载缺少的原版字体并核对 SHA-256。Windows 和 macOS 使用相同的字体清单，Mac 可将 `python` 换为 `python3`。从本地源码 ZIP 构建时，第一条命令可加 `--offline` 禁止下载。

```sh
python scripts/prepare-macos.py --assets-only
python frontend/tools/validate_assets.py
```

构建后用 `python frontend/tools/validate_assets.py --runtime build/gui-x64/frontend/Release/assets` 检查 Windows 部署目录。Mac 应再加 `--macos` 并指定应用包内的 `Contents/Resources/assets`。若旧目录留有不再使用的字体或图片，请在新构建目录部署。文字版不需要字体。

GUI 使用 SDL 3.2.16 和 SDL_ttf 3.2.2。Windows 开发机的 `third_party/` 中保存了两个 VC 开发包。这些包包含各自的头文件、CMake 配置及 x86、x64、ARM64 三套库。以下摘要对应当前留存的输入文件。

| 本地文件 | SHA-256 |
| --- | --- |
| `third_party/SDL3-devel-3.2.16-VC.zip` | `05c63e401c388cf3cc822d57d28753301428895677b495a43c2e9ac5f0fa84ff` |
| `third_party/SDL3_ttf-devel-3.2.2-VC.zip` | `67805c5babfc49ca0c56882dc9b8cabbcdd1e6f9edde10ddac91ddb38f3afb8c` |

另一台 Windows 开发机可把两个经过核对的 ZIP 复制到项目的 `third_party/`，解压命令如下。

```powershell
Expand-Archive -LiteralPath third_party/SDL3-devel-3.2.16-VC.zip -DestinationPath third_party
Expand-Archive -LiteralPath third_party/SDL3_ttf-devel-3.2.2-VC.zip -DestinationPath third_party
```

解压后应分别出现 `third_party/SDL3-3.2.16/cmake/SDL3Config.cmake` 和 `third_party/SDL3_ttf-3.2.2/cmake/SDL3_ttfConfig.cmake`。SDL 发布版本的来源见 [SDL 3.2.16](https://github.com/libsdl-org/SDL/releases/tag/release-3.2.16) 和 [SDL_ttf 3.2.2](https://github.com/libsdl-org/SDL_ttf/releases/tag/release-3.2.2)。

Mac 可使用源码包内的字体和场景绘制代码。用 `python3 scripts/prepare-macos.py` 校验并提取固定版本的 macOS 框架。自备开发包时将 `SIMULATOR_FRAMEWORK_DIR` 指向含两个 `.framework` 目录的父目录。CLI 构建使用源码包中的 SQLite，SQLite 的来源和校验值见[SQLite 说明](../third_party/sqlite/README.md)。

## 字体来源与随包许可

[字体清单](../frontend/fonts.json)列出上游提交、原始路径、SHA-256 和对应许可。以下字体均使用未经修改的官方 OTF，保留随包的版权声明和 SIL Open Font License 1.1 全文。可随商业游戏分发，请勿将字体单独售卖。参见 [OFL 常见问题](https://openfontlicense.org/ofl-faq/)。

| 字体 | 用途 | 随包许可 |
| --- | --- | --- |
| [思源黑体](https://github.com/adobe-fonts/source-han-sans) | 中文正文与强调 | `SourceHanSans-OFL.txt` |
| [思源宋体](https://github.com/adobe-fonts/source-han-serif) | 中文标题 | `SourceHanSerif-OFL.txt` |
| [IBM Plex Sans](https://github.com/IBM/plex) | 西文正文与财务数字 | `IBMPlexSans-OFL.txt` |
| [Source Serif 4](https://github.com/adobe-fonts/source-serif) | 西文标题 | `SourceSerif4-OFL.txt` |

游戏启动时从本地 `assets/` 读取字体。源码仓库保留许可和校验清单，OTF 仅进入本机资源目录、离线源码包和应用包。
