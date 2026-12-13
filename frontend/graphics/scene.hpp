#pragma once
#include "model.hpp"
#include "quality.hpp"
#include <deque>

namespace gui { namespace gfx {

// Kept in float4 units to give C++, MSL and HLSL an identical layout.
struct Uniforms {
    V4 camera,oldCamera,sun,sky,world,quality,size,player,layout,temporal,passInfo;
    V4 trace,samples,lighting,surface,grade,lens,historyInfo;
    V4 sources[maxFixtures],power[maxFixtures],dial;
};
static_assert(sizeof(V4)==16 && sizeof(Uniforms)==688,"shader constants");
struct Technique {
    int width=0,height=0,outW=0,outH=0,shadow=0,light=1,filter=1;
    int upscale=0;
    bool guided=false;
    bool operator!=(const Technique& b) const;
    bool sameSize(const Technique& b) const {
        return width==b.width && height==b.height && outW==b.outW && outH==b.outH;
    }
    bool sameReconstruction(const Technique& b) const {
        return filter>1 && filter==b.filter && upscale==b.upscale && guided==b.guided && sameSize(b);
    }
    bool sameMetalTargets(const Technique& b) const {
        return sameSize(b) && filter==b.filter && (light>1)==(b.light>1);
    }
    // Raw colour, depth, motion, visibility, both output histories and,
    // when enabled, three RGBA16F and one R16F guides for ray reconstruction.
    std::uint64_t targetBytes() const {
        return std::uint64_t(outW)*outH*16+std::uint64_t(width)*height*(guided?50:24);
    }
};
inline std::uint64_t geometryAllowance(const GraphicsCapabilities& caps) {
    if(caps.memoryMiB>0 && caps.usedMiB>.78f*caps.memoryMiB) return 0;
    if(limitedCache(caps)) return 32ull<<20;
    return caps.memoryMiB>=7500?192ull<<20:64ull<<20;
}
inline bool canKeepSurfaces(const GraphicsCapabilities& caps,const Technique& active,const Technique& requested) {
    // Never retain an oversized previous viewport when the player downsizes.
    // Leave room for the swapchain, vendor contexts and in-flight uploads.
    const auto largest=std::max(active.targetBytes(),requested.targetBytes());
    return !limitedCache(caps) && caps.memoryMiB>=4800 && caps.usedMiB>=0 && caps.usedMiB<caps.memoryMiB*.72f &&
           largest<(448ull<<20) && caps.usedMiB+float(requested.targetBytes())/1048576.f<caps.memoryMiB*.8f;
}
inline bool canKeepReconstruction(const GraphicsCapabilities& caps,const Technique& a,const Technique& b) {
    // The desk expands horizontally. Treat a new monitor, SDK, preset or
    // guide layout as a cold start and release the now-obsolete contexts.
    return a.filter>1 && a.filter==b.filter && a.upscale==b.upscale && a.guided==b.guided &&
           a.outH==b.outH && a.outW!=b.outW && canKeepSurfaces(caps,a,b) &&
           (!a.guided || caps.memoryMiB>=8500);
}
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
