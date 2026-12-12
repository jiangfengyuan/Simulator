#pragma once
#include "model.hpp"

namespace gui { namespace gfx {

// Kept in float4 units to give C++, MSL and HLSL an identical layout.
struct Uniforms {
    V4 camera,oldCamera,sun,sky,world,quality,size,player,layout,temporal,passInfo;
};
static_assert(sizeof(V4)==16 && sizeof(Uniforms)==176,"shader constants");
struct Technique {
    int width=0,height=0,outW=0,outH=0,shadow=0,light=1,filter=1;
    bool guided=false;
    bool operator!=(const Technique& b) const;
};
class Scene {
public:
    Uniforms u{};
    Mesh mesh;
    Technique mode{};
    SDL_Rect viewport{};
    bool active=false,changed=false,reset=true,reallocate=false;
    int counter=0;
    void plan(const Frame&,Telemetry&);
    void prepare(const Frame&,Telemetry&);
    void invalidate() {valid=false;}
    void report(const Frame&,Telemetry&);
private:
    Technique previous;
    bool valid=false;
    int profile=-1,options=-1,samples=0;
    float gpuMean=0;
    int scaleLevel=0;
    float lastTime=0;
};
}} // namespace gui::gfx
