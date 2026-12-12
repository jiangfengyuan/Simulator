#define SDL_MAIN_HANDLED
#include "app.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <chrono>
#include <iostream>
#include <string>

namespace {

int integer(const char* value, int fallback) {
    try {
        return std::stoi(value);
    } catch (const std::exception&) {
        return fallback;
    }
}

bool parse(int argc, char** argv, gui::Options& options, std::string& error) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg=="--slot" || arg=="--start" || arg=="--save" || arg=="--acceptance") options.direct=true;
        auto next = [&](std::string& target) {
            if (i + 1 >= argc) return false;
            target = argv[++i];
            return true;
        };
        if (arg == "--acceptance") options.acceptance = true;
        else if (arg == "--demo") options.demo = true;
        else if (arg == "--slot") { if (!next(options.slot) || !gui::validSlot(options.slot)) { error = "--slot 需要 1–48 位字母、数字、下划线或连字符。"; return false; } }
        else if (arg == "--start") { if (!next(options.start)) { error = "--start 缺少行业代号。"; return false; } }
        else if (arg == "--save") { if (!next(options.savePath)) { error = "--save 缺少路径。"; return false; } }
        else if (arg == "--preferences") { if (!next(options.preferencePath)) { error = "--preferences 缺少路径。"; return false; } }
        else if (arg == "--output-dir") { if (!next(options.outputDirectory)) { error = "--output-dir 缺少目录。"; return false; } }
        else if (arg == "--width") { std::string value; if (!next(value)) return false; options.width = integer(value.c_str(), 1280); }
        else if (arg == "--height") { std::string value; if (!next(value)) return false; options.height = integer(value.c_str(), 720); }
        else if (arg == "--text-scale") { std::string value; if (!next(value)) return false; options.textScale = integer(value.c_str(), 100); }
        else if (arg == "--acceptance-limit") { std::string value; if (!next(value)) return false; options.acceptanceLimit = integer(value.c_str(), 0); }
        else if (arg == "--quit-after-frames") { std::string value; if (!next(value)) return false; options.quitAfterFrames = integer(value.c_str(), 0); }
        else if (arg == "--expect-week") { std::string value; if (!next(value)) return false; options.expectedWeek = integer(value.c_str(), 0); }
        else if (arg == "--expect-cash") {
            std::string value;
            if (!next(value)) { error="--expect-cash 缺少金额。"; return false; }
            try { options.expectedCash = std::stoll(value); }
            catch(const std::exception&) { error="--expect-cash 金额无效。"; return false; }
        }
        else if (arg == "--help") {
            std::cout << "simulator_gui [--slot main] [--start retail] [--save path] [--text-scale 100|150]\n"
                         "              [--width 1280 --height 720] [--output-dir gui-acceptance] [--acceptance]\n"
                         "Existing saves are opened, never overwritten by --start. New games use gui-<slot>.sqlite3.\n";
            return false;
        } else { error = "未知参数 " + arg; return false; }
    }
    options.width = std::max(720, options.width);
    options.height = std::max(480, options.height);
    options.textScale = options.textScale == 150 ? 150 : 100;
    if (options.acceptance) {
        const auto tag = std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
        options.start = "retail";
        if (options.savePath.empty()) options.savePath = options.outputDirectory + "/retail-" + tag + ".sqlite3";
        options.preferencePath = options.outputDirectory + "/preferences-" + tag + ".cfg";
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    gui::Options options;
    std::string error;
    if (!parse(argc, argv, options, error)) {
        if (!error.empty()) {
            std::cerr << error << "\n";
            return 2;
        }
        return 0;
    }
    SDL_SetMainReady();
    gui::App app;
    try {
        if (!app.initialize(options, error)) {
            std::cerr << error << "\n";
            if(!options.acceptance) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Simulator 初始化失败", error.c_str(), nullptr);
            return 1;
        }
        return app.run();
    } catch (const std::exception& exception) {
        error = exception.what();
        std::cerr << "Fatal: " << error << "\n";
        if(!options.acceptance) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Simulator 运行失败", error.c_str(), nullptr);
        return 1;
    }
}
