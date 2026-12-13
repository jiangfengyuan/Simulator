#pragma once
#include <cstddef>

namespace gui { namespace gfx {

// Reference machines for players, separate from the live device budgets
// and editable graphics presets. A reference never enables a feature.
struct HardwareTarget {
    const char *tier, *os, *processor, *graphics, *memory, *goal;
    const char* note=nullptr;
};
struct HardwarePlatform {
    const char* name;
    const char* memoryLabel;
    const HardwareTarget* targets;
    int count;
    const char* note;
};

constexpr HardwareTarget windowsTargets[]={
    {"最低配置","Windows 10 22H2 64 位","Intel Core i7-6700K 或 AMD Ryzen 5 2600X",
     "GeForce GTX 970 4 GB 或 Radeon RX 480 8 GB","8 GB","1080p · 中画质 · 常规光照 · 30 FPS"},
    {"推荐配置","Windows 11 64 位","Intel Core i5-12600K 或 AMD Ryzen 7 5800X",
     "GeForce RTX 3070 Ti 8 GB 或 Radeon RX 6800 XT 16 GB","16 GB","1440p · 高画质 · 60 FPS"},
    {"极致配置","Windows 11 64 位","Intel Core i7-14700K 或 AMD Ryzen 7 7800X3D",
     "GeForce RTX 4070 Ti SUPER 16 GB 或 Radeon RX 9070 XT 16 GB","32 GB","4K · 极致画质 · 高档光追"},
    {"超级配置","Windows 11 64 位","Intel Core i9-14900K 或 AMD Ryzen 9 9950X3D2 Dual Edition",
     "GeForce RTX 5090 32 GB","64 GB","4K · 极致画质 · Ultra 混合路径追踪",
     "实验性全路径追踪需在「路径追踪」中另行确认。"}
};

constexpr HardwareTarget armTargets[]={
    {"最低配置","Windows 11 on Arm","Qualcomm Snapdragon X Plus",
     "集成 Adreno GPU","16 GB","1080p · 低画质 · 常规光照 · 30 FPS"},
    {"推荐配置","Windows 11 on Arm","NVIDIA RTX Spark N1X",
     "集成 Blackwell RTX GPU","32 GB","1440p · 高画质 · 标准光追 · 60 FPS"}
};

constexpr HardwareTarget macTargets[]={
    {"最低配置","macOS 27","Apple M1",
     "片上 GPU","16 GB","1080p · 中画质 · 常规光照 · 30 FPS"},
    {"推荐配置","macOS 27","Apple M2 Pro",
     "片上 GPU","16 GB","1440p · 高画质 · 常规光照 · 60 FPS"},
    {"极致配置","macOS 27","Apple M4 Max",
     "片上 GPU","36 GB","4K · 极致画质 · 高档光追"},
    {"超级配置","macOS 27","Apple M5 Ultra",
     "片上 GPU","128 GB（测试目标）","4K · 极致画质 · Ultra 混合路径追踪",
     "M5 Ultra 的 Mac Studio 可选 96、256 或 512 GB 统一内存。"}
};

template<std::size_t N>
constexpr HardwarePlatform referencePlatform(const char* name,const char* memoryLabel,
                                             const HardwareTarget (&targets)[N],const char* note) {
    return {name,memoryLabel,targets,int(N),note};
}

constexpr HardwarePlatform hardwarePlatforms[]={
    referencePlatform("Windows x64","系统内存",windowsTargets,
        "启动需要 Direct3D 12 与 Shader Model 6.0。光追需 DXR 1.1 和 Shader Model 6.5。"),
    referencePlatform("Windows ARM64","统一内存",armTargets,
        "使用原生 ARM64 程序。统一内存由 CPU 和 GPU 共享，光追需驱动支持。"),
    referencePlatform("macOS","统一内存",macTargets,
        "仅支持 Apple 芯片。CPU 与 GPU 共享统一内存。")
};
constexpr int platformCount=sizeof(hardwarePlatforms)/sizeof(hardwarePlatforms[0]);

}} // namespace gui::gfx
