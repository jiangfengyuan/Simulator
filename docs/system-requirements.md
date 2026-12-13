# MimiEnterprise · 系统配置

在「显示与性能 → 设备」打开「本机信息」，或选择 Windows x64、Windows ARM64、macOS 查看分档。可以在任意平台查阅全部配置。切换参考表不会应用设置、改写草稿或推进经营时间。

**最低、推荐、极致、超级是硬件参考档。** 64 位图形版保留低、中、高、极高、极致五档画质、自定义选项与三种渲染偏好。超级配置面向 4K 极致画质下的 Ultra 混合路径追踪。实验性全路径追踪始终需要单独确认。

下表列的是验收目标。帧率以关闭插帧后的真实帧计，分辨率指整个输出窗口。实测覆盖范围见[下方记录](#实测范围)。极致与超级档暂不承诺固定帧率。

## Windows x64

| 项目 | 最低配置 | 推荐配置 | 极致配置 | 超级配置 |
| --- | --- | --- | --- | --- |
| 操作系统 | Windows 10 22H2 64 位 | Windows 11 64 位 | Windows 11 64 位 | Windows 11 64 位 |
| 处理器 | Intel Core i7-6700K 或 AMD Ryzen 5 2600X | Intel Core i5-12600K 或 AMD Ryzen 7 5800X | Intel Core i7-14700K 或 AMD Ryzen 7 7800X3D | Intel Core i9-14900K 或 AMD Ryzen 9 9950X3D2 Dual Edition |
| 图形设备 | GeForce GTX 970 4 GB 或 Radeon RX 480 8 GB | GeForce RTX 3070 Ti 8 GB 或 Radeon RX 6800 XT 16 GB | GeForce RTX 4070 Ti SUPER 16 GB 或 Radeon RX 9070 XT 16 GB | GeForce RTX 5090 32 GB |
| 系统内存 | 8 GB | 16 GB | 32 GB | 64 GB |
| 画面目标 | 1080p · 中画质 · 常规光照 · 30 FPS | 1440p · 高画质 · 60 FPS | 4K · 极致画质 · 高档光追 | 4K · 极致画质 · Ultra 混合路径追踪 |

每列中处理器和显卡各选一款。显卡容量与系统内存分开计算。以上是桌面型号，[RTX 3070 Ti](https://www.nvidia.com/en-us/geforce/graphics-cards/30-series/rtx-3070-3070ti/) 为 8 GB，[RTX 5090](https://www.nvidia.com/en-us/geforce/graphics-cards/50-series/rtx-5090/) 为 32 GB。超级配置的 AMD 处理器采用官方桌面型号 [Ryzen 9 9950X3D2 Dual Edition](https://www.amd.com/en/products/processors/desktops/ryzen/9000-series/amd-ryzen-9-9950x3d2-dual-edition.html)。未查到 AMD 对 `Ryzen 9 9950HX3D2` 的正式产品说明。

原生三维渲染要求 Direct3D 12 和 Shader Model 6.0。光追另需 DXR 1.1、Shader Model 6.5 与成功创建的着色器管线。推荐档的高画质从标准光追开始，能力不足时回退至常规光照。[Windows 10 22H2 已结束常规支持](https://learn.microsoft.com/en-us/lifecycle/announcements/windows-10-end-of-support)，保留为最低兼容目标。Windows x86 仅保留为兼容测试目标。

## Windows ARM64

| 项目 | 最低配置 | 推荐配置 |
| --- | --- | --- |
| 操作系统 | Windows 11 on Arm | Windows 11 on Arm |
| 处理器 | Qualcomm Snapdragon X Plus | NVIDIA RTX Spark N1X |
| 图形设备 | 集成 Adreno GPU | 集成 Blackwell RTX GPU |
| 统一内存 | 16 GB | 32 GB |
| 画面目标 | 1080p · 低画质 · 常规光照 · 30 FPS | 1440p · 高画质 · 标准光追 · 60 FPS |

[Snapdragon X Plus 与 Adreno](https://learn.microsoft.com/en-us/surface/tech-specs/surface-laptop-snapdragon-tech-specs) 作为常规光照的入门测试平台。[RTX Spark N1X](https://www.nvidia.com/en-us/products/rtx-spark/) 采用 Grace CPU 与 Blackwell RTX GPU，厂商列出的系统为 Windows 11。两档均使用原生 ARM64 程序。Windows 10 on Arm 仅作兼容性研究，尚未验证启动或驱动。ARM64 暂只列出最低与推荐两档。

[统一内存](https://docs.nvidia.com/rtx-spark/rtx-spark-porting-guide/latest/uma/umacuda.html) 由 CPU 和 GPU 共享。上表容量指整机内存。游戏按 DXGI 本地段预算管理图形资源，不将保留的专用区域与共享区域重复相加。增强版只加载与进程架构匹配的厂商库。

## macOS

| 项目 | 最低配置 | 推荐配置 | 极致配置 | 超级配置 |
| --- | --- | --- | --- | --- |
| 操作系统 | macOS 27 | macOS 27 | macOS 27 | macOS 27 |
| 处理器 | Apple M1 | Apple M2 Pro | Apple M4 Max | Apple M5 Ultra |
| 图形设备 | 片上 GPU | 片上 GPU | 片上 GPU | 片上 GPU |
| 统一内存 | 16 GB | 16 GB | 36 GB | 128 GB（测试目标） |
| 画面目标 | 1080p · 中画质 · 常规光照 · 30 FPS | 1440p · 高画质 · 常规光照 · 60 FPS | 4K · 极致画质 · 高档光追 | 4K · 极致画质 · Ultra 混合路径追踪 |

仅支持 [macOS 27 兼容的 Apple 芯片 Mac](https://support.apple.com/en-us/127255)。M1 和 M2 Pro 从常规光照开始。MetalFX、光线查询和硬件加速能力分别检测，图形预算取自 Metal 建议工作集。

**M5 Ultra 的 128 GB 指游戏测试目标。** [Apple 的 Mac Studio 规格](https://www.apple.com/mac-studio/specs/)列出 M5 Ultra 的 96、256 和 512 GB 选项。若按这一目标选择 M5 Ultra 实机，需用 256 GB 或 512 GB 款。搭载 128 GB 统一内存的 M5 Max 属于另一款芯片。

## 画质与本机测试

- 在「画质总览」查看起始画质，在「设备 → 本机信息」核对 GPU、线程、内存和驱动。选择「检测我的设备」测量约一分钟，预览建议，再决定是否应用。只调整自动项。
- 8 GB 档限制最近场景的 CPU 模型缓存至 24 MiB、GPU 几何缓存至 32 MiB，并关闭第二套视口和重建上下文的保留。活动场景、当前渲染目标与在途命令另计。预算紧张时可进一步清空闲置 GPU 缓存。
- 显存预算小于 2,800 MiB 时从低档开始。高分屏上可先选「帧率至上」，单独比较重建模式。手动光追、路径追踪和 DLSS 档位由玩家控制。若所需驱动能力缺失，界面显示当前回退方式，保留原选择。
- 回归测试用能力组合验证策略。实机验收应关闭插帧、保持相同窗口和管理簿宽度，用 [渲染验证流程](rendering.md)记录正在生效的档位、P95 和低帧表现。

## 实测范围

[原生构建和存档互通记录](https://github.com/jiangfengyuan/Simulator/actions/runs/49072673744)对应提交 `d205527`。下表区分能启动、能正确绘制和能达到目标帧率这三件事。

| 环境 | 已验证 | 仍待实机确认 |
| --- | --- | --- |
| Windows 11 x64 本机 | RTX 5070 Ti Laptop，Direct3D 12，含原生、DLAA、混合与全路径追踪的 [4K 实测](graphics-results.md) | Windows 10 22H2 和四档桌面硬件的帧率 |
| Windows 11 ARM64 原生运行器 | 15 项测试通过。Direct3D 12 WARP 软件渲染回读园区、总经理室和办公桌画面 | Snapdragon X Plus 与 RTX Spark 的实际帧率、驱动与内存压力，RTX Spark 的 DLSS |
| macOS 27.0.1 arm64 运行器 | 19 项测试通过。Apple 虚拟 GPU 上通过 3 个 Metal 场景、10 组画质检查和 15 组离线应用图形检查。复验了读档、分支、应用替换和签名 | M1 和 M2 Pro 的常规光照，M4 Max 和 M5 Ultra 的硬件光追、路径追踪与 MetalFX |

Mac 与 Windows x64 双向交换存档、Mac 转 Windows ARM64 共三条路线均完成 26 周挑战，逐表核对的 12 张经营数据表一致。虚拟 GPU 和 WARP 的结果仅用于功能验证。

## 正式构建

按 [构建说明](build.md) 准备本机依赖。Windows 使用 `win-x64-release` 或 `win-arm64-release`，Mac 使用 `mac-arm64-release`。以 Apple 芯片 Mac 为例，在具有 [macOS 27 SDK 的 Xcode](https://developer.apple.com/xcode/system-requirements) 下运行以下命令。

```sh
cmake --preset mac-arm64-release
cmake --build --preset mac-arm64-release --parallel
ctest --preset mac-arm64-release --output-on-failure
```

Windows 将命令中的预设名替换为对应架构。跨架构编译后须在匹配的系统上运行测试。正式 Mac 预设把部署目标和应用最低系统版本设为 27.0。旧的 `mac-arm64-gui` 保留用于兼容性构建、CI 和离线源码验证。两者拥有独立构建目录。
