#include "build_info.hpp"

#if defined(__aarch64__) || defined(_M_ARM64)
#define SIMULATOR_ARCH "arm64"
#elif defined(__x86_64__) || defined(_M_X64)
#define SIMULATOR_ARCH "x64"
#elif defined(__i386__) || defined(_M_IX86)
#define SIMULATOR_ARCH "x86"
#else
#define SIMULATOR_ARCH "unknown"
#endif

const char* simulatorBuildInfo() {
    return "{\"version\":\"" SIMULATOR_VERSION "\",\"commit\":\"" SIMULATOR_COMMIT
           "\",\"source\":\"" SIMULATOR_CORE_HASH "\",\"desktop\":\"" SIMULATOR_DESKTOP_HASH
           "\",\"platform\":\"" SIMULATOR_PLATFORM "\",\"arch\":\"" SIMULATOR_ARCH "\"}\n";
}
