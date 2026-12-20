#include "game.hpp"

#include <algorithm>
#include <climits>
#include <stdexcept>

namespace gui {
bool parseInteger(const std::string& value, long long& number) {
    const auto first = !value.empty() && (value[0] == '-' || value[0] == '+') ? 1u : 0u;
    if (first == value.size() || value.find_first_not_of("0123456789", first) != std::string::npos)
        return false;
    try {
        number = std::stoll(value);
        return true;
    } catch (const std::out_of_range&) {
        return false;
    }
}

bool parseOptions(int argc, const char* const* argv, Options& options, std::string& error) {
    error.clear();
#ifdef __APPLE__
    int duration = 0;
#endif
    auto fail = [&](const std::string& message) { error = message; return false; };
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help") return false;
        if (arg == "--demo") return fail("本构建没有演示适配器，请省略 --demo 使用真实经营存档。");
#ifdef __APPLE__
        if (arg == "--benchmark") {
            options.benchmarkSeconds = 300;
            continue;
        }
#endif
        if (arg == "--graphics-check") {options.graphicsCheck = true;continue;}
        if (arg == "--smoke") {options.graphicsSmoke=true;continue;}
#ifdef _WIN64
        if (arg == "--warp") {options.warp=true;continue;}
#endif
        if (arg == "--quality-matrix") {options.qualityMatrix=true;continue;}
        if (arg == "--calibrate") {options.calibrate=true;continue;}
        if (arg == "--compat") {options.compatibility = true;continue;}
        if (arg == "--acceptance") {
            options.acceptance = options.direct = true;
            continue;
        }
        if (i+1 >= argc || !argv[i+1][0] || std::string(argv[i+1]).compare(0,2,"--") == 0)
            return fail(arg + " 缺少参数值或选项无效。");
        const std::string value = argv[++i];
        if (arg == "--slot") {
            if (!validSlot(value)) return fail("--slot 需要 1–48 位英文字母、数字、下划线或连字符。");
            options.slot = value;
            options.explicitSlot = true;
            options.direct = true;
        } else if (arg == "--start") {
            options.start = value;
            options.direct = true;
        } else if (arg == "--save") {
            options.savePath = value;
            options.direct = true;
        } else if (arg == "--preferences") options.preferencePath = value;
        else if (arg == "--import") options.importPath = value;
        else if (arg == "--output-dir") options.outputDirectory = value;
        else if (arg == "--study-profile") {
            if (value!="standard" && value!="high" && value!="dlaa" && value!="extreme" && value!="dlss-quality" &&
                value!="fsr" && value!="xess" && value!="metalfx" && value!="rr" && value!="quality-rr")
                return fail("--study-profile 支持 standard、high、dlaa、extreme、dlss-quality、fsr、xess、metalfx、rr 或 quality-rr。");
            options.studyProfile=value;
        } else {
            long long number;
            if (!parseInteger(value, number)) return fail(arg + " 需要有效的整数。");
            if (arg == "--expect-cash") {
                options.expectedCash = number;
                options.checkCash = true;
                continue;
            }
            if (number <= 0 || number > INT_MAX) return fail(arg + " 需要正整数且不能超出范围。");
            const int n = static_cast<int>(number);
            if (arg == "--width" || arg == "--height") {
                if (n > 16384) return fail(arg + " 超出窗口尺寸上限 16384。");
                if (arg == "--width") options.width = std::max(720, n);
                else options.height = std::max(480, n);
            } else if (arg == "--text-scale") {
                if (n < 100 || n > 200 || n%25) return fail("--text-scale 支持 100、125、150、175、200。");
                options.explicitScale = true;
                options.textScale = n;
            } else if (arg == "--study-frames" && n>=60 && n<=3600) options.studyFrames=n;
            else if (arg == "--study-runs" && n<=5) options.studyRuns=n;
            else if (arg == "--acceptance-limit") options.acceptanceLimit = n;
            else if (arg == "--quit-after-frames") options.quitAfterFrames = n;
            else if (arg == "--expect-week" && n <= sim::maxWeek) options.expectedWeek = n;
#ifdef __APPLE__
            else if (arg == "--sample-seconds" && n <= 3600) duration = n;
#endif
            else return fail("未知选项或数值超出范围 " + arg);
        }
    }
    if((options.studyFrames && (!options.graphicsCheck || options.compatibility)) ||
       ((options.studyRuns || !options.studyProfile.empty()) && !options.studyFrames))
        return fail("帧时间研究需要 --graphics-check --study-frames 60–3600，可选 --study-runs 1–5。");
    if(options.warp && !options.graphicsSmoke)
        return fail("--warp 仅用于 Windows 64 位 --graphics-check --smoke 图片验证。");
    if(options.graphicsSmoke && (!options.graphicsCheck || options.qualityMatrix || options.studyFrames ||
                                 options.calibrate || options.compatibility))
        return fail("--smoke 需要独立的 --graphics-check，不与其他采样或兼容模式混用。");
    if(options.qualityMatrix && (!options.graphicsCheck || options.calibrate || options.studyFrames || options.compatibility))
        return fail("独立画质对照需要 --graphics-check --quality-matrix。");
    if(options.calibrate && (!options.graphicsCheck || options.studyFrames || options.compatibility))
        return fail("设备检测请使用 --graphics-check --calibrate，需要原生渲染并与帧时间研究分开运行。");
    if(options.graphicsCheck) {
        if(options.direct || options.acceptance || options.quitAfterFrames || options.benchmarkSeconds ||
           options.outputDirectory.empty() || !options.preferencePath.empty() || !options.importPath.empty())
            return fail("--graphics-check 需要独立的 --output-dir，不能指定存档、个人偏好或其他验收模式。");
        options.direct=true;
    }
    if (options.acceptanceLimit && !options.acceptance)
        return fail("--acceptance-limit 需要同时指定 --acceptance。");
    if (options.acceptance && options.quitAfterFrames)
        return fail("验收请使用 --acceptance-limit 控制步数，不能用 --quit-after-frames 提前退出。");
    if ((options.expectedWeek || options.checkCash) && !options.quitAfterFrames)
        return fail("重启检查需要指定 --quit-after-frames。");
    if (!options.importPath.empty() && (!options.explicitSlot || !options.start.empty() ||
        !options.savePath.empty() || options.acceptance))
        return fail("--import 需要指定一个全新 --slot，不能与 --start、--save 或 --acceptance 同用。");
#ifdef __APPLE__
    if (options.benchmarkSeconds) {
        if (options.direct || !options.preferencePath.empty() ||
            options.quitAfterFrames || options.outputDirectory.empty())
            return fail("--benchmark 需要独立的 --output-dir，不使用已有存档和偏好。");
        if (duration) options.benchmarkSeconds = duration;
        options.direct = true;
    } else if (duration) return fail("--sample-seconds 需要 --benchmark。");
#endif
    return true;
}
} // namespace gui
