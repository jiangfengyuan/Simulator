# MimiEnterprise · 系统配置

以下是 64 位图形版的开发和验收目标。最低配置可使用常规光照，不要求硬件光追或厂商 SDK。推荐配置用于选择首次启动画质。具体帧率取决于输出尺寸、场景、驱动和供电，配置表不代表对应机器已完成实测。

## Windows x64

| 项目 | 最低配置 | 推荐配置 |
| --- | --- | --- |
| 操作系统 | Windows 10 Home 64 位 | Windows 10 Home 64 位或 Windows 11 |
| 处理器 | Intel Core i7-6700K 或 AMD Ryzen 5 2600X | Intel Core i5-12600K 或 AMD Ryzen 7 5800X |
| 内存 | 8 GB | 16 GB |
| NVIDIA | GeForce GTX 970，4 GB | GeForce RTX 3070 Ti，8 GB |
| AMD | Radeon RX 480，8 GB | Radeon RX 6800 XT，16 GB |
| 初始建议 | 中画质、常规光照 | 高画质，驱动支持时启用标准光追 |

显卡任选一款。桌面版 RTX 3070 Ti 依据 [NVIDIA 标准规格](https://www.nvidia.com/en-us/geforce/graphics-cards/30-series/rtx-3070-3070ti/)按 8 GB GDDR6X 设定。原生渲染器检查 Direct3D 12 和 Shader Model 6.0。光追另需 DXR 1.1、Shader Model 6.5 与成功创建的着色器管线。Windows x86 只保留为兼容测试目标。

## Windows ARM64

| 项目 | 最低配置目标 | 推荐配置目标 |
| --- | --- | --- |
| 操作系统 | Windows 10 Home 64 位 on Arm（待验证） | Windows 10 Home 64 位 on Arm（待验证）或 Windows 11 on Arm |
| 处理器平台 | NVIDIA RTX Spark | NVIDIA RTX Spark |
| 系统内存预算 | 8 GB | 16 GB |
| 初始建议 | 中画质、常规光照 | 高画质，DXR 与本地预算满足条件时启用标准光追 |

[RTX Spark 官方系统支持](https://www.nvidia.com/en-us/products/rtx-spark/)列出 Windows 11。现有 RTX Spark N1X 产品采用 NVIDIA Grace CPU 和 Blackwell RTX GPU，优先在 Windows 11 on Arm 上验收。保留 Windows 10 ARM64 的程序构建目标，Windows 10 上的显卡驱动、DLSS 与实际启动尚未验证。8 GB / 16 GB 是游戏内存档位，不表示市售设备具备对应 SKU。

RTX Spark 的 [统一内存](https://docs.nvidia.com/rtx-spark/rtx-spark-porting-guide/latest/uma/umacuda.html)中，DXGI 本地预算已覆盖专用区域和可共享区域。游戏读取本地段预算，避免把二者重复相加。增强版只加载与进程架构匹配的 NVIDIA 库。

## macOS

| 项目 | 最低配置 | 推荐配置 |
| --- | --- | --- |
| 操作系统 | macOS 27 | macOS 27 |
| 处理器 | Apple M1 | Apple M2 Pro |
| 统一内存 | 16 GB | 16 GB |
| 初始建议 | 中画质、常规光照 | 高画质、常规光照 |

仅提供 Apple 芯片 arm64 版。MetalFX、光线查询和硬件加速能力分别检测。即使支持光线查询，M1 和 M2 Pro 也不会在首次运行自动选择光追。实际预算取自 Metal 建议工作集，系统总内存与 GPU 预算分行显示。

## 画质与本机测试

- 进入「画质总览」查看起始档位，进入「设备」核对实际 GPU、线程、内存和驱动。选择「检测我的设备」测量约一分钟，预览建议，再决定是否应用。只调整自动项。
- 8 GB 档限制最近场景的 CPU 模型缓存至 24 MiB、GPU 几何缓存至 32 MiB，并关闭第二套视口和重建上下文的保留。活动场景、当前渲染目标与在途命令另计。预算紧张时可进一步清空闲置 GPU 缓存。
- 显存预算小于 2,800 MiB 时从低档开始。高分屏上可先选「帧率至上」，单独比较重建模式。手动光追、路径追踪和 DLSS 档位由玩家控制。若所需驱动能力缺失，界面显示当前回退方式，保留原选择。
- 回归测试用能力组合验证策略。实机验收应关闭插帧、保持相同窗口和管理簿宽度，用 [渲染验证流程](rendering.md)记录正在生效的档位、P95 和低帧表现。

## 实测范围

[原生构建和存档互通记录](https://github.com/jiangfengyuan/Simulator/actions/runs/49072673744)对应提交 `d205527`。下表区分能启动、能正确绘制和能达到目标帧率这三件事。

| 环境 | 已验证 | 仍待实机确认 |
| --- | --- | --- |
| Windows 11 x64 本机 | RTX 5070 Ti Laptop，Direct3D 12，含原生、DLAA、混合与全路径追踪的 [4K 实测](graphics-results.md) | Windows 10、表列最低和推荐显卡的帧率 |
| Windows 11 ARM64 原生运行器 | 15 项测试通过。Direct3D 12 WARP 软件渲染回读园区、总经理室和办公桌画面 | RTX Spark 的硬件加速、统一内存压力和 DLSS，Windows 10 on Arm 驱动与启动 |
| macOS 27.0.1 arm64 运行器 | 19 项测试通过。Apple 虚拟 GPU 上通过 3 个 Metal 场景、10 组画质检查和 15 组离线应用图形检查。复验了读档、分支、应用替换和签名 | M1 和 M2 Pro 的实机帧率、MetalFX 及支持光追的 Apple 芯片表现 |

Mac 与 Windows x64 双向交换存档、Mac 转 Windows ARM64 共三条路线均完成 26 周挑战，逐表核对的 12 张经营数据表一致。虚拟 GPU 和 WARP 的结果仅用于功能验证。

## 正式构建

按 [构建说明](build.md) 准备本机依赖。Windows 使用 `win-x64-release` 或 `win-arm64-release`，Mac 使用 `mac-arm64-release`。以 Apple 芯片 Mac 为例，在具有 [macOS 27 SDK 的 Xcode](https://developer.apple.com/xcode/system-requirements) 下运行以下命令。

```sh
cmake --preset mac-arm64-release
cmake --build --preset mac-arm64-release --parallel
ctest --preset mac-arm64-release --output-on-failure
```

Windows 将命令中的预设名替换为对应架构。跨架构编译后须在匹配的系统上运行测试。正式 Mac 预设把部署目标和应用最低系统版本设为 27.0。旧的 `mac-arm64-gui` 保留用于兼容性构建、CI 和离线源码验证。两者拥有独立构建目录。
