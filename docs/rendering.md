# MimiEnterprise · 原生沙盘和性能验收

从设置进入「显示与性能」。先在「设备」页确认实际显卡、渲染器、光照和重建方式，再调整「画质」。按 Ctrl+F11 查看真实帧率、帧时间分布和提交速率。相机固定观察方向，滚轮缩放，拖动平移，0 复位。B 收起或展开本周管理簿，可以拖动书脊。点击楼、房间或工作台时，地点和已选公司一起传给业务页。

## 如何选画质

| 渲染偏好 | 自动照明 | GPU 时间超出目标后 |
| --- | --- | --- |
| 分辨率优先 | 设备支持光追且独显内存足够时启用反射与遮蔽 | 保持沙盘输出像素，先降低光照与阴影开销 |
| 光照优先 | 可用时选择混合路径追踪 | 先降低沙盘的内部采样分辨率，持续超预算再减轻追踪负担 |
| 帧率至上 | 常规阴影和较低的起始采样分辨率 | 按帧时间调节内部采样，自动预算以 120 个真实帧为目标 |

显式指定照明会覆盖该档的自动照明决策。重建选「原生」会按沙盘输出像素运行内置时域抗锯齿。其余方式将场景重建到视口大小。文字、表格和按钮直接在窗口输出分辨率绘制。帧率上限、垂直同步、显卡、散热和电源策略都会影响实测结果。选择「开启」帧生成会调整同步策略，倍率包含一个真实帧。不同硬件、驱动和 SDK 会提供不同的可用倍率。

画面中的时间与经营时间分开。季节每 13 个经营周变更，循环一天约 20 分钟，可以固定为清晨、白天、黄昏或夜晚。天气可随季节变化，也能固定为晴、雾、雨或雪。关掉环境动效不会改变任何订单。所有显示选项保存在玩家本地偏好里。

## 平台与回退

- Windows x64 和 ARM64 设备层使用 Direct3D 12。构建使用主机 Windows SDK 的 DXC 编译 SM 6.0 与 6.5 着色器。沙盘需要 SM 6.0，内联光追还会查询 DXR Tier 1.1、SM 6.5 和管线创建结果。
- Windows x86 使用 SDL3 的 Direct3D 12 二维渲染器。原生设备无法启动时也可执行 `MimiEnterprise.exe --compat`。设备页会记录当前路径。需要从构建中去掉三维后端时使用 `-DMIMI_NATIVE=OFF`。
- Apple 芯片 Mac 使用 Metal。运行时分别检查光线查询和 [MetalFX 时域重建](https://developer.apple.com/documentation/metalfx/mtlfxtemporalscaler)的系统版本与设备能力。MetalFX 需要 macOS 13 或更高版本。Apple 端目前保留真实帧呈现。实机流程见 [macOS](macos.md#桌面复验)。
- 普通包内置时域重建、阴影和设备支持的光追。可选 SDK 缺失、驱动不支持或初始化失败时会关闭对应选项。ARM64 编译使用独立的 aarch64 库。ARM64 交叉编译不能证明具体 Windows on Arm 或 NVIDIA 设备已通过实测。
- [CPU 探测](../frontend/graphics/processor.cpp)使用核心拓扑、能效类别、共享缓存大小或 Apple 性能核心数量控制并行生成。每个街区独立构建，再按固定编号拼接。不会改系统亲和性、驱动或电源设置。模型测试逐字节比较串行与并行结果。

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

1. 上传变化的顶点、索引和字形，必要时重建稳定几何的光追加速结构。
2. 从太阳方向生成阴影图。光栅化主可见表面，计算材质、深度和运动向量。光追模式加入射线查询，路径模式额外估算间接光。运动物件不进入静态加速结构，间接光和镜面反射因此是近似的。
3. 使用当前与上一帧的相机、抖动、运动和深度重建场景。切换场景、画质、环境或大幅跳转时丢弃旧历史。启用 DLSS 光线重建时还提供法线与粗糙度、漫反射、镜面反射和命中距离。
4. 将沙盘放回视口，再绘制管理簿和交互层。每次只有一个提供方控制呈现。帧生成单独处理无界面的场景和覆盖层，离开沙盘后停止插帧。输入、周报和存档不会以插帧频率执行。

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

### Direct3D 调试

`MIMI_D3D_DEBUG=1` 请求 Windows 图形工具中的调试层。消息写入标准错误，设备错误会中断验收。性能复测前请关闭调试层。Direct3D 12 的六段时间戳分别记录准备、阴影、场景着色、时域重建、合成和插帧输入准备。合计不包含 SDK 在呈现时额外提交的命令、CPU 等待或屏幕扫描。不可用的阶段留空。

使用已安装的 [Microsoft PIX](https://devblogs.microsoft.com/pix/pixtool/) 启动游戏即可在 GPU 捕获中查找 `MimiEnterprise /` 前缀的事件。首次可用默认无厂商组件的 x64 构建，在固定白天的园区对照几何上传、阴影、追踪、时域重建和管理簿的 GPU 工作。游戏运行和内置计时不依赖 PIX。捕获、测试存档、截图、驱动信息和性能报告只保留在本机。
### 可复现的真实帧对照

使用同一台设备、驱动、供电模式及窗口尺寸。用单独的空目录运行，测试期间保持窗口可见。每个场景预热 48 帧，测量时关闭插帧与垂直同步。测试期间按 Esc 中止。

```powershell
& $exe --graphics-check --width 3840 --height 2160 --study-frames 600 --study-runs 3 --output-dir build/perf-new
python tests/verify_study.py build/perf-new --frames 600 --runs 3 --rays --baseline build/perf-old
```

首次采样省略 `--baseline`。场景覆盖园区、平移、缩放、雨天城市、黄昏、夜间、总经理室、办公桌以及连续进楼返回。场景切换的第一帧保留在统计中。每组画面在计时结束后只保存一次。帧数范围为 60 到 3600，轮次为 1 到 5。兼容渲染器使用常规 `--graphics-check`。

`frames.csv` 记录帧间隔、GPU 完成后读回的时间样本、CPU 录制及提交等待、镜头位置和实际设置。GPU 读回通常落后若干帧。提交耗时包含 CPU 侧的等待，与 GPU 时间可能重叠。`study.csv` 记录 P95、P99、最慢 1% 帧的平均耗时换算的 FPS、超过 50 毫秒次数与峰值内存。校验脚本从逐帧数据重新计算统计量，并按场景比较各轮中位数。
