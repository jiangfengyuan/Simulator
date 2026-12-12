#include "app.hpp"
#include "paths.hpp"

#include <chrono>
#include <memory>
#include <mutex>

namespace gui {

std::string uniqueTag() {
    return std::to_string(std::chrono::system_clock::now().time_since_epoch().count());
}

bool resolvePaths(Options& options, std::string& error) {
    const bool testing=options.acceptance || options.benchmarkSeconds || options.graphicsCheck;
#ifdef __APPLE__
    if((testing && options.outputDirectory.empty()) ||
       (!testing && (options.savePath.empty() || options.preferencePath.empty() || options.outputDirectory.empty()))) {
        std::unique_ptr<char,decltype(&SDL_free)> directory(SDL_GetPrefPath("Jiangfengyuan","Simulator"),SDL_free);
        if(!directory || !*directory) {
            error=std::string("无法创建用户数据目录：")+SDL_GetError();
            return false;
        }
        options.dataDirectory=directory.get();
    }
    options.rememberSlot=!testing && options.savePath.empty();
    if(options.outputDirectory.empty())
        options.outputDirectory=joinPath(options.dataDirectory,testing ? "Acceptance/"+uniqueTag() : "Screenshots");
#else
    if(options.outputDirectory.empty()) options.outputDirectory="gui-acceptance";
#endif
    if(testing) {
        if(!SDL_CreateDirectory(options.outputDirectory.c_str())) {
            error=std::string("无法创建验收目录：")+SDL_GetError();
            return false;
        }
        const auto tag=uniqueTag();
        options.dataDirectory=options.outputDirectory;
        options.start="retail";
        if(options.savePath.empty()) options.savePath=joinPath(options.outputDirectory,"retail-"+tag+".sqlite3");
        if(options.preferencePath.empty()) options.preferencePath=joinPath(options.outputDirectory,"preferences-"+tag+".cfg");
        if(SDL_GetPathInfo(options.preferencePath.c_str(),nullptr) || options.preferencePath==options.savePath ||
           options.preferencePath.size()<5 || options.preferencePath.compare(options.preferencePath.size()-4,4,".cfg")) {
            error="验收需要独立、尚不存在的 .cfg 偏好文件。";
            return false;
        }
    }
    return true;
}

struct FileSelection {
    std::mutex mutex;
    bool done=false;
    std::string file, error;
};

namespace {
// SDL may call this after the event loop exits or on a worker thread.
void SDLCALL selected(void* userdata,const char* const* files,int) {
    std::unique_ptr<std::shared_ptr<FileSelection>> owner(static_cast<std::shared_ptr<FileSelection>*>(userdata));
    auto& result=**owner;
    std::lock_guard<std::mutex> lock(result.mutex);
    if(!files) result.error=SDL_GetError();
    else if(files[0]) result.file=files[0];
    result.done=true;
}
}

void App::chooseImport() {
    if(selection_) return;
    static const SDL_DialogFileFilter filters[]={{"MimiEnterprise","sav;db;sqlite;sqlite3"}};
    selection_=std::make_shared<FileSelection>();
    SDL_ShowOpenFileDialog(selected,new std::shared_ptr<FileSelection>(selection_),window_,filters,1,nullptr,false);
}

void App::finishImport() {
    auto result=selection_;
    std::lock_guard<std::mutex> lock(result->mutex);
    if(!result->done) return;
    selection_.reset();
    if(!result->error.empty()) { slotError_=result->error; return; }
    if(result->file.empty()) return;
    if(game_->importTo(result->file,"import-"+uniqueTag(),slotError_)) {
        home_=false;
        afterLoad();
    } else game_->notify(slotError_,true);
}

} // namespace gui
