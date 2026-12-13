# MimiEnterprise · 原生沙盘和性能验收

从设置进入「显示与性能」。先在「设备 → 本机信息」确认实际显卡、渲染器、光照和重建方式。切换至相邻的 Windows x64、Windows ARM64 或 macOS 标签可查阅硬件配置表，保留待应用的画质草稿。按 Ctrl+F11 查看真实帧率、帧时间分布和提交速率。相机固定观察方向，滚轮缩放，拖动平移，0 复位。B 收起或展开本周管理簿，可以拖动书脊。点击楼、房间或工作台时，地点和已选公司一起传给业务页。

## 如何选画质

[系统配置](system-requirements.md)列出最低、推荐、极致与超级四档硬件目标。Windows ARM64 暂列前两档。选中参考档只显示配置要求。可对照 [4K 真实帧复测](graphics-results.md)了解不同光照和重建组合的成本。进入「画质总览」选取**偏好**和**整体画质**。偏好决定自动项先保住什么。整体画质有低、中、高、极高、极致，也可使用设备推荐。调整单项即进入自定义。主动换模板会先提示哪些手动覆盖将被清掉。

| 偏好 | 默认目标与起点 | 自动项超预算时 |
| --- | --- | --- |
| 分辨率优先 | 保留沙盘原生像素。可使用 DLAA。常规和 RT 目标 60，PT 目标 45 个真实帧/秒 | 先降低间接光开销，再降低自动阴影等项目 |
| 光照优先 | 快速光追设备在极高档起用混合 PT。重建默认从质量档开始 | 先调节重建、局部采样和自动光线重建，再评估自动光照档 |
| 帧率至上 | 默认常规照明，自动预算 120 个真实帧/秒 | 降低自动采样与几何负担，保留指定的照明和重建器 |

手动设置有效的帧率上限会改变上述预算。控制器观察 GPU 耗时和显存压力，忽略单次尖峰及 CPU 限制。超负荷持续 86 个有效样本后最多下调一级，恢复至少等待 221 个样本，反复过载会延长等待。手动光追、路径追踪、DLSS 档位和光线重建不会被负载控制器重写。硬件不支持或 SDK 初始化失败时，设备页显示原因。分辨率、显示模式等变更有 15 秒确认时间。

### 哪些选项影响画面

| 分组 | 主要操作 | 推荐观察位置 |
| --- | --- | --- |
| 模型与材质 | 分别调节模型、过滤、植被、远景与人车密度 | 园区入口、城市路口和临街立面 |
| 光照与阴影 | 阴影图、环境遮蔽、接触阴影、局部光和反射 | 百叶窗下、茶几脚与落地灯 |
| 光线追踪 | 标准、高、极致。独立设置粗糙反射、软阴影及射线距离 | 固定黄昏与雨后天气，检查玻璃、积水、车影和黄铜包边 |
| 路径追踪 | 标准混合 PT、Ultra 混合 PT、单独确认的实验性全路径追踪 | 夜间总经理室的窗边冷光、沙发旁的暖光和办公桌台灯 |
| 超分辨率 | 本地原生 TAA、DLSS、FSR、XeSS、MetalFX。DLSS 可选超级性能、性能、平衡、质量或 DLAA | 细窗格、远景招牌、键盘边缘。文字与管理簿始终按窗口输出像素绘制 |
| 帧生成与延迟 | 按能力选择插帧倍率和低延迟选项。倍率包含一个真实帧 | 用 Ctrl+F11 分别核对真实渲染和呈现速率 |
| 后期处理 | 调节曝光、映射、辉光、锐化、暗角与镜头效果 | 同一机位比较白天高光和夜间暗部 |

标准混合 PT 默认为两次漫反射，Ultra 默认为四次。可在 1 至 6 次间手选。内置重建支持关闭静止累积，或选择 16、64、256 帧。使用厂商重建时由对应 SDK 管理历史。全路径追踪包含相机射线，负荷和运动噪点更高，需另行确认。选择「极致」不会自动勾选实验功能。DLAA 与 DLSS 光线重建（RR）是两项设置。两者叠加的成本可能很高，可单独关闭 RR 或用 DLSS 质量档比较。

### 先比较，再决定

1. 选择「画面对比」。A 是当前设置，B 是草稿。两侧固定同一机位、时刻和天气，关闭插帧和垂直同步。预热后各统计 48 个真实帧，显示平均帧率、1% 低帧、P95 和可获取的 GPU 分段耗时。
2. 拖动分割线或按左右键，滚轮放大。选择「返回设置」继续编辑，「还原」放弃草稿，「应用设置」确认。
3. 「检测我的设备」依次测量园区、城市平移、雨后街道、夜景、总经理室和进出建筑，每段约 10 秒。检查最慢的一段和内存压力。可以先对比推荐，再确认是否记录。推荐绑定当前设备，只对自动项生效。手动模板需切回「设备推荐」才采用新档位。

画面时间与经营时间分开。季节每 13 个经营周变更，一天循环约 20 分钟。可固定清晨、白天、黄昏或夜晚，固定晴朗、薄雾、小雨、降雪或雨后。窗口、画面与设备建议只写本地偏好。对比、校准及切换场景均不会结算本周。

## 平台与回退

- Windows x64 和 ARM64 设备层使用 Direct3D 12。构建使用主机 Windows SDK 的 DXC 编译 SM 6.0 与 6.5 着色器。沙盘需要 SM 6.0，内联光追还会查询 DXR Tier 1.1、SM 6.5 和管线创建结果。
- Windows x86 使用 SDL3 的 Direct3D 12 二维渲染器。原生设备无法启动时也可执行 `MimiEnterprise.exe --compat`。设备页会记录当前路径。需要从构建中去掉三维后端时使用 `-DMIMI_NATIVE=OFF`。
- Apple 芯片 Mac 使用 Metal。运行时分别检查光线查询和 [MetalFX 时域重建](https://developer.apple.com/documentation/metalfx/mtlfxtemporalscaler)的系统版本与设备能力。MetalFX 需要 macOS 13 或更高版本。Apple 端目前保留真实帧呈现。实机流程见 [macOS](macos.md#桌面复验)。
- 普通包内置时域重建、阴影和设备支持的光追。可选 SDK 缺失、驱动不支持或初始化失败时会关闭对应选项。ARM64 编译使用独立的 aarch64 库。ARM64 交叉编译不能证明具体 Windows on Arm 或 NVIDIA 设备已通过实测。
- [CPU 探测](../frontend/graphics/processor.cpp)使用核心拓扑、能效类别、共享缓存大小或 Apple 性能核心数量控制并行生成。每个街区独立构建，再按固定编号拼接。不会改系统亲和性、驱动或电源设置。模型测试逐字节比较串行与并行结果。

### 首次启动的设备策略

| 可用能力 | 首次启动建议 | 后续调整 |
| --- | --- | --- |
| GTX 970、RX 480、8 GB 系统内存 | 中档，常规光照。当前 GPU 预算不足 2800 MiB 时为低档 | 先调整阴影图与模型，再检查街区平移 |
| RTX 20 / 30、RX 6000 | 满足显存和驱动要求时从高档、标准 RT 开始 | RTX 20 / 30 不会自动开启 RR。保留手动重建器与 RT 选择 |
| RTX 40 / 50、较高预算的 Radeon | 按实际显存预算、光追能力和偏好选择起点，最高自动选到极高 | 想要光照优先，可在雨天城市和全宽办公桌复测。原生 DLAA 下自动 RR 还要求极致模板和足够显存 |
| Snapdragon X Plus 与集成 Adreno | 低画质，常规光照 | 可运行本机检测，已有的实测建议和玩家指定值优先 |
| RTX Spark N1X | 32 GB 的统一内存机型从高档起步，满足 DXR 与预算时启用标准 RT | 依据 DXGI 本地段预算调节，不重复计入共享容量。显存预算紧张时下调起始档 |
| Apple 芯片 | 按统一内存、Metal 建议工作集、光线查询和硬件加速分别分档 | M1、M2 Pro 先从常规光照开始。MetalFX 可用时另行比较质量和性能 |

RTX 5090 和 M5 Ultra 也先按设备能力选安全起点，自动推荐最高为极高。超级配置的测试方式是手选极致画质和 Ultra 混合路径追踪。

GPU 预算由系统动态提供，可能低于显卡标称容量。无法识别的型号仍按可用能力分档。启动时分别读取设备能力、已有实测记录和玩家手动值。选择「极致」可保留全精度间接光及反射的默认设置，不会自动启用实验全路径。

## 本机增强构建

先完成 [SDL 和字体准备](packaging.md#在另一台开发机补齐依赖)。标准构建无需下载额外 SDK。开发机如已有以下官方压缩包，可放在 `build/vendor-downloads/` 下，按需启用。

| 本机组件 | 压缩包 | 使用路径 |
| --- | --- | --- |
| [NVIDIA Streamline](https://github.com/NVIDIAGameWorks/Streamline/releases/tag/v2.14.16) | `streamline-sdk-v2.14.16.zip` 或 `streamline-sdk-v2.14.16-aarch64.zip` | DLSS 超分辨率与抗锯齿、光线重建、Reflex、帧生成 |
| [AMD FidelityFX](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK/releases) | `FidelityFX-SDK-2.4.0.zip` | FSR 超分辨率和帧生成，x64 |
| [Intel XeSS](https://github.com/intel/xess/releases) | `XeSS_SDK_3.0.2.zip` | XeSS 超分辨率、XeLL 和 XeSS 帧生成，x64 |

```powershell
python scripts/prepare-graphics.py --only nv intel amd
cmake -S . -B build/enhanced -G "Visual Studio 18 2026" -A x64 -DSIMULATOR_BUILD_GUI=ON "-DMIMI_VENDOR_SDK_ROOT=$PWD/build/vendor-sdk"
cmake --build build/enhanced --config Release --parallel
ctest --test-dir build/enhanced -C Release --output-on-failure
.\build\enhanced\frontend\Release\MimiEnterprise.exe
```

[准备脚本](../scripts/prepare-graphics.py)只校验本地文件。每个压缩包的 SHA-256 必须匹配，已有目录会逐文件复核。仅需某一组件时可改用 `--only nv`、`--only intel`、`--only amd` 或 `--only nvarm`。Windows ARM64 需另选构建目录和 `-A ARM64`。CMake 按目标架构选择 SDK，逐个检查 DLL 的 PE 机器类型，再复制限定的 DLL 到可执行程序旁边的 `vendor/`。本机增强构建与标准发布构建应使用不同目录。SDK 和这些运行库不进 Git，也不放入标准源码包和玩家 ZIP。

若需在同一台开发机创建单独的试玩目录，先执行普通安装，再显式安装私有运行库组件。使用新的空目录，避免混入其他版本的 DLL 和玩家存档。保留这一目录供本机使用。

```powershell
cmake --install build/enhanced --config Release --prefix out/enhanced
cmake --install build/enhanced --config Release --prefix out/enhanced --component MimiLocalSDK
.\out\enhanced\bin\MimiEnterprise.exe
```

## 绘制流程

[Canvas](../frontend/graphics/canvas.cpp)收集文字、图形和沙盘区域。两种设备层共用 [Scene](../frontend/graphics/scene.cpp)、[材质与光照](../frontend/graphics/materials.h) 和模型。建筑、窗格、树木、街区、办公室、地图和行业图标由代码构造，运行时不下载图像。不同光照模式保留同一套几何与点击区域。

1. CPU 根据缓存和核心拓扑构建模型。静态街区、室内家具和局部灯具可跨帧保留。车辆和行人通过独立变换更新，光追时更新对应实例。桌面、园区两种视口可分开保留重建历史及上下文。低内存设备只保留当前视口，显存压力升高时释放闲置资源。
2. 太阳投影与遮挡几何未变化就复用阴影。三维光追先记录可见面的编号和法线，再对可见像素着色。Direct3D 12 常规光照在预算允许时也能跳过被挡住的表面。低预算时保留前向绘制。
3. [混合照明](../frontend/graphics/transport.h)按材料、法线和深度边界判定能否复用相邻采样。经济与分区档只共享间接光和部分粗糙反射。轮廓、精细镜面和全精度档逐像素求交。射线测试覆盖晴雨日夜、百叶窗遮挡、侧窗入光、屏幕和多盏局部灯光。
4. [全路径追踪](../frontend/graphics/bounce.h)在独立管线里追踪相机射线。每个交点估计太阳与局部光贡献，按混合概率采样 GGX 和漫反射，后续反弹使用俄罗斯轮盘终止。极致模板每个主交点采样三条路径。静止画面可继续积累。移动、换场景、改天气或改画质时减少或清除历史。
5. 内置重建利用深度、抖动和运动向量。在粗糙表面按[同一三角形的邻域](../frontend/graphics/reconstruct.h)限制孤立亮点，保护锐利倒影。启用 DLSS 光线重建时还提供法线与粗糙度、漫反射、镜面反射和命中距离。窗口 UI 在沙盘重建后合成，分辨率独立于间接光和超分辨率。
6. 每次只有一个提供方控制呈现。帧生成分开提交无界面的场景和覆盖层，离开沙盘后停用。输入、经营周和存档由应用逻辑驱动。运行性能测试时测量的是真实渲染，SDK 报告的额外帧单独计数。

## 可重复的图形检查

使用新的空目录。窗口验收与图形采样都使用隔离进度。不要传入玩家存档。对照前记录驱动、设备、电源状态、窗口实际像素和重建器。

```powershell
$exe = ".\build\enhanced\frontend\Release\MimiEnterprise.exe"
& $exe --acceptance --output-dir out/desk-check
& $exe --graphics-check --width 3840 --height 2160 --output-dir out/graphics-4k
python tests/verify_graphics.py out/graphics-4k
& $exe --compat --graphics-check --width 1280 --height 720 --output-dir out/graphics-compat
python tests/verify_graphics.py out/graphics-compat
```

`graphics.csv` 含实际窗口和沙盘内部像素、光照、重建器、真实帧数、渲染速率、P95 帧间隔、GPU 耗时和呈现计数。每个采样点先预热 20 帧，画质档和双倍插帧以 240 个真实帧平移镜头，多帧生成记录 120 个真实帧。这里的 `display_fps` 来自提交数量与计时，含 SDK 报告的额外帧。显示器刷新率、丢帧和端到端延迟应另行测量。截图是应用实际绘制的帧。窗口输出为 4K 时，沙盘只占扣除书簿和导航之后的区域。

`verify_graphics.py` 检查实际像素、场景完整性、帧计数及分段总和。已确认设备能力时可附加 `--require 03-path scaler-2 scaler-3 scaler-4 generation-2 multiframe-2`，使回退或没有插帧的情况报错。编号 2、3、4、5 依次代表 DLSS、FSR、XeSS、MetalFX。默认按显卡厂商选择呈现器。开发者可在单个测试进程中用 `MIMI_FRAME_PROVIDER=fsr`、`xess` 或 `off` 切换呈现路径，仍由 SDK 检查支持情况。测试结束应还原环境变量。

### 原生画面快速检查

```powershell
& $exe --graphics-check --smoke --width 960 --height 600 --output-dir build/scene-smoke
python tests/verify_graphics.py build/scene-smoke --backend "Direct3D 12" --require smoke-campus smoke-office smoke-desk
```

在 macOS 上换用应用包内的 `Contents/MacOS/MimiEnterprise`，校验时将后端设为 `Metal`。该命令逐一绘制白天园区、黄昏总经理室和夜间办公桌，每处预热 4 帧、采样 6 帧。检查器读取三个输出画面的像素，检查尺寸、颜色变化、绘制数量、帧计数和场景差异。

无独立显卡的 Windows 64 位测试机可在 `--smoke` 后显式加 `--warp`，将校验后端设为 `"Direct3D 12 WARP"`。WARP 的性能不能用来推断显卡速度，也无法证明 RTX Spark 驱动已通过验证。正常游戏和帧时间研究不会自动进入 WARP。测试只能写入独立目录，禁止传入玩家存档和个人偏好。

### 固定场景与本机校准

```powershell
& $exe --graphics-check --width 1280 --height 720 --quality-matrix --output-dir build/lighting
python tests/verify_graphics.py build/lighting
& $exe --graphics-check --width 3840 --height 2160 --calibrate --output-dir build/calibration
```

`--quality-matrix` 固定机位、天气、时间和几何，在雨后园区、夜雨城市、日间总经理室、夜间办公桌、夜间总经理室采样。支持全路径追踪的设备会覆盖常规、三档 RT、两档混合 PT 和实验全路径。另有五个模板和当前设备支持的 DLAA、RR 组合，最多 45 组。测试读取截图像素对比照明，并核对三角形数量、有效分辨率和生效档位。像素差异只能证明路径确实产生不同画面。可追加 `--require full-office-night pt2-lamp dlaa-rt dlaa-pt dlaa-rr quality-rr full-rr` 对增强设备作严格验收。

`--calibrate` 实际驱动检测流程，保存设备结果及推荐预览的截图，检查返回时原机位、设置和经营状态。实机验收须使用独立目录。检测输出不写入玩家偏好。

在 Direct3D 12 开发机上，可给单个测试进程设置 `MIMI_DISABLE_RAYS=1` 模拟无光追，叠加 `MIMI_FORWARD_RASTER=1` 验证低显存绘制。两种测试仍需跑相同的常规照明和五个模板。重新进行性能实测前清除这些测试变量。

### Direct3D 调试

`MIMI_D3D_DEBUG=1` 请求 Windows 图形工具中的调试层。消息写入标准错误，设备错误会中断验收。性能复测前请关闭调试层。Direct3D 12 的六段时间戳分别记录准备、阴影、场景着色、时域重建、合成和插帧输入准备。合计不包含 SDK 在呈现时额外提交的命令、CPU 等待或屏幕扫描。不可用的阶段留空。

使用已安装的 [Microsoft PIX](https://devblogs.microsoft.com/pix/pixtool/) 启动游戏即可在 GPU 捕获中查找 `MimiEnterprise /` 前缀的事件。首次可用默认无厂商组件的 x64 构建，在固定白天的园区对照几何上传、阴影、追踪、时域重建和管理簿的 GPU 工作。游戏运行和内置计时不依赖 PIX。捕获、测试存档、截图、驱动信息和性能报告只保留在本机。

### 可复现的真实帧对照

使用同一台设备、驱动、供电模式及窗口尺寸。用单独的空目录运行，测试期间保持窗口可见。常规场景预热 48 帧，极致组的固定机位 PT 预热 256 帧，测量时关闭插帧与垂直同步。测试期间按 Esc 中止。

```powershell
& $exe --graphics-check --width 3840 --height 2160 --study-frames 600 --study-runs 3 --output-dir build/perf-new
python tests/verify_study.py build/perf-new --frames 600 --runs 3 --rays --baseline build/perf-old
```

首次采样省略 `--baseline`。场景覆盖园区、平移、缩放、雨天城市、黄昏、夜间、总经理室、办公桌以及连续进楼返回。场景切换的第一帧保留在统计中。首轮各机位在计时结束后保存一张截图，连续进楼只记录逐帧数据。帧数范围为 60 到 3600，轮次为 1 到 5。兼容渲染器使用常规 `--graphics-check`。

不同平台使用相同的九段路线。设置 `--study-profile` 选择重建器和照明组合，省略该参数时使用 `standard`。拒绝不支持的组合，不能以静默回退的结果充当对应档位的成绩。

| 测试参数 | 重建 | 追踪档位 |
| --- | --- | --- |
| `standard` | 沙盘原生 TAA | 常规、高 RT、标准混合 PT |
| `dlaa` | DLAA | 同上 |
| `dlss-quality`、`fsr`、`xess`、`metalfx` | 对应厂商质量档 | 同上 |
| `rr` | DLAA 加光线重建 | 高 RT、标准混合 PT |
| `quality-rr` | DLSS 质量加光线重建 | 高 RT、标准混合 PT |
| `extreme` | 沙盘原生 TAA，全精度 | 极致 RT、Ultra 混合 PT、实验全路径 |

标准路线以极高模板为基础，将模型固定为高、人车繁忙、阴影 4096、反射开启、间接光分区，以便与旧版同路线对照。`extreme` 使用极致模型和全精度，单独记录，避免把不同参数混为一次前后对比。

```powershell
& $exe --graphics-check --width 3840 --height 2160 --study-profile dlaa --study-frames 600 --study-runs 3 --output-dir build/study-dlaa
python tests/verify_study.py build/study-dlaa --frames 600 --runs 3 --rays --profile dlaa --target-rt 60 --target-pt 45
```

`--target-rt` 和 `--target-pt` 分别约束所有 RT 和混合 PT 场景的真实帧率中位数。只有匹配的每段路线均达标才通过。实验全路径成绩独立列出。无光追设备省略 `--rays` 及追踪目标，只测常规光照。

`frames.csv` 记录帧间隔、GPU 完成后读回的时间样本、CPU 录制及提交等待、镜头位置和实际设置。GPU 读回通常落后若干帧。提交耗时包含 CPU 侧的等待，与 GPU 时间可能重叠。`study.csv` 记录 P95、P99、最慢 1% 帧的平均耗时换算的 FPS、超过 50 毫秒次数与峰值内存。校验脚本从逐帧数据重新计算统计量，并按场景比较各轮中位数。
