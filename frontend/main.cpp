#define SDL_MAIN_HANDLED
#include "app.hpp"
#include "business/desk.hpp"
#include "build_info.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <exception>
#include <iostream>
#include <string>

static int runGame(int argc, char** argv) {
    if (argc==2 && std::string(argv[1])=="--build-info") {
        std::cout << simulatorBuildInfo();
        return 0;
    }
    SDL_SetMainReady();
    struct Shutdown { ~Shutdown() { SDL_Quit(); } } shutdown;
    gui::App app;
    gui::Options options;
    std::string error;
    if (!gui::WorldDesk::parseLaunch(app,argc,argv,options,error)) {
        if (!error.empty()) {
            std::cerr << error << "\n";
            return 2;
        }
        std::cout << "MimiEnterprise --build-info\n"
                     "MimiEnterprise [--world] [--slot main] [--start retail --start-year 2010 --city Guangzhou]\n"
                     "              [--mode local|mainland|cross-border --partner-city Hong-Kong] [--seed n] [--challenge]\n"
                     "              [--world-check --output-dir new-directory] [--text-scale 100|125|150|175|200]\n"
                     "MimiEnterprise --legacy [--slot main] [--start retail] [--save path]\n"
                     "              [--width 1280 --height 720] [--preferences path.cfg] [--output-dir dir] [--acceptance [--acceptance-limit n]]\n"
                     "              [--quit-after-frames n [--expect-week w] [--expect-cash amount]]\n"
                     "              [--import old.sav|old.sqlite3 --slot unused-name] [--compat]\n"
                     "              [--graphics-check --output-dir dir [--smoke | --calibrate | --quality-matrix |\n"
                     "               --study-frames 600 [--study-runs 3] [--study-profile name]]]\n"
#ifdef _WIN64
                     "Windows software renderer check: --graphics-check --smoke --warp --output-dir dir\n"
#endif
                     "Study profiles: standard, high, dlaa, extreme, dlss-quality, rr, quality-rr, fsr, xess, metalfx.\n"
#ifdef __APPLE__
                     "              [--world-check --offscreen [--motion-preview] --output-dir new-directory]\n"
                     "              [--benchmark --output-dir dir [--sample-seconds 300]]\n"
#endif
                     "Worlds/world-<slot>.sqlite3 is independent of legacy gui-<slot>.sqlite3. No save is overwritten by --start.\n";
        return 0;
    }
    try {
#ifdef _WIN64
        // Never select the test adapter for normal play, even if the process
        // inherited an environment variable from a CI shell.
        SDL_SetHintWithPriority("MIMI_TEST_WARP", options.warp ? "1" : "0", SDL_HINT_OVERRIDE);
#endif
        if (!app.initialize(options, error)) {
            std::cerr << error << "\n";
            if(!options.graphicsCheck && !options.acceptance && !options.benchmarkSeconds && !options.quitAfterFrames) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MimiEnterprise 初始化失败", error.c_str(), nullptr);
            return 1;
        }
        return app.run();
    } catch (const std::exception& exception) {
        error = exception.what();
        std::cerr << "Fatal: " << error << "\n";
        if(!options.graphicsCheck && !options.acceptance && !options.benchmarkSeconds && !options.quitAfterFrames) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "MimiEnterprise 运行失败", error.c_str(), nullptr);
        return 1;
    }
}

#if defined(_WIN32) && defined(_MSC_VER)
#include "windows_arguments.hpp"
int wmain(int argc,wchar_t** argv) { return runUtf8(argc,argv,runGame); }
#else
int main(int argc,char** argv) { return runGame(argc,argv); }
#endif
