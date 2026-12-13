#pragma once
#include "canvas.hpp"

namespace gui { namespace gfx {

struct RunSummary {
    float fps=0,p95=0,low=0,ms=-1,memory=-1,shade=-1,resolve=-1;
    int width=0,height=0,target=0;
    std::string lighting,scaler;
};
struct DisplayEditor {
    Preferences draft{};
    bool warn=false,replacing=false;
    int templateIndex=0;
    // Local device is page zero. Reference pages never modify the draft.
    int hardwarePage=0,hardwareTier=0;
    Uint64 expires=0;
    int oldX=0,oldY=0,oldW=0,oldH=0;
    bool oldFullscreen=false,hadMode=false;
    SDL_DisplayMode oldMode{};
    std::string message;
    View scene{},origin{};
    // Each measured frame belongs to exactly one side of an A/B capture
    // or to one automatic benchmark leg. No nested UI loop is needed.
    enum class Stage { Idle, Pair, Test, Inspect, Results };
    Stage stage=Stage::Idle;
    int side=0,frame=0,recommend=0,slowest=0,target=0,pairFrames=80;
    bool pressure=false;
    Uint64 since=0,last=0;
    int gpuCount=0,phaseCount=0;
    double gpu=0,shade=0,resolve=0;
    float peak=-1,split=.5f,zoom=1,cx=.5f,cy=.5f;
    bool drag=false;
    SDL_FRect image{};
    std::array<RunSummary,6> stats{};
    std::vector<double> intervals;
    std::shared_ptr<Comparison> proof;
    bool running() const {return stage==Stage::Pair || stage==Stage::Test;}
    void resetLeg() {
        frame=0;since=last=0;peak=-1;intervals.clear();
        gpuCount=phaseCount=0;gpu=shade=resolve=0;
    }
    void end() {
        proof.reset();stage=Stage::Idle;resetLeg();side=0;
        drag=false;warn=replacing=false;zoom=1;cx=cy=split=.5f;
    }
};
}} // namespace gui::gfx
