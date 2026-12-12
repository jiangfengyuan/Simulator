#pragma once
#include "model.hpp"
#include "quality.hpp"
#include <deque>

namespace gui { namespace gfx {

// Kept in float4 units to give C++, MSL and HLSL an identical layout.
struct Uniforms {
    V4 camera,oldCamera,sun,sky,world,quality,size,player,layout,temporal,passInfo;
    V4 trace,samples,lighting,surface,grade,lens,historyInfo;
    V4 sources[maxFixtures],power[maxFixtures];
};
static_assert(sizeof(V4)==16 && sizeof(Uniforms)==672,"shader constants");
struct Technique {
    int width=0,height=0,outW=0,outH=0,shadow=0,light=1,filter=1;
    int upscale=0;
    bool guided=false;
    bool operator!=(const Technique& b) const;
};
class Scene {
public:
    Uniforms u{};
    Mesh mesh;
    ResolvedGraphicsSettings resolved{};
    Technique mode{};
    SDL_Rect viewport{};
    bool active=false,changed=false,reset=true,reallocate=false;
    int counter=0;
    void plan(const Frame&,Telemetry&);
    void prepare(const Frame&,Telemetry&);
    void invalidate() {valid=false;shadowKey=0;}
    bool updateShadow();
    void report(const Frame&,Telemetry&);
private:
    Technique previous;
    std::deque<Mesh> recent;
    void loadMesh(const View&,const Preferences&,const GraphicsCapabilities&);
    bool valid=false;
    QualityController controller;
    std::uint64_t shadowKey=0;
    V4 shadowSun{};
    int shadowSize=0;
    float actorTime=-1;
    float lastTime=0;
    int still=0;
};
}} // namespace gui::gfx
