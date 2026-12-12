#include "interpolation.hpp"
#include <xell/xell_d3d12.h>
#include <xess_fg/xefg_swapchain_d3d12.h>
#include <algorithm>
#include <cmath>
#include <iostream>

namespace gui { namespace gfx {
namespace {
struct XePresent final : FrameProvider {
    Library latency,fg;
    xell_context_handle_t xell=nullptr;
    xefg_swapchain_handle_t context=nullptr;
    uint32_t frame=0,maximum=1,current=1;
    int maxMultiplier() const override {return int(maximum)+1;}
    bool enabled=false,reset=true;
    UINT64 previous=0;
#define LINK(fn) decltype(&fn) fn##Api=nullptr
    LINK(xellD3D12CreateContext);LINK(xellDestroyContext);LINK(xellSetSleepMode);
    LINK(xellSleep);LINK(xellAddMarkerData);
    LINK(xefgSwapChainD3D12CreateContext);LINK(xefgSwapChainSetLatencyReduction);
    LINK(xefgSwapChainD3D12InitFromSwapChainDesc);LINK(xefgSwapChainD3D12GetSwapChainPtr);
    LINK(xefgSwapChainSetEnabled);LINK(xefgSwapChainSetPresentId);LINK(xefgSwapChainDestroy);
    LINK(xefgSwapChainD3D12TagFrameResource);LINK(xefgSwapChainTagFrameConstants);
    LINK(xefgSwapChainGetLastPresentStatus);
    LINK(xefgSwapChainD3D12GetInitializationParameters);LINK(xefgSwapChainSetNumInterpolatedFrames);
#undef LINK
    ~XePresent() override {
        // The device drops the final reference to the DXGI interface first.
        if(context) xefgSwapChainDestroyApi(context);
        if(xell) xellDestroyContextApi(xell);
    }
    IDXGISwapChain3* open(Presentation& p) override {
        const auto dir=sdkDirectory(L"intel");
        if(!latency.open(dir,L"libxell.dll") || !fg.open(dir,L"libxess_fg.dll")) return nullptr;
#define LOAD(library,fn) if(!library.load(#fn,fn##Api)) return nullptr
        LOAD(latency,xellD3D12CreateContext);LOAD(latency,xellDestroyContext);
        LOAD(latency,xellSetSleepMode);LOAD(latency,xellSleep);LOAD(latency,xellAddMarkerData);
        LOAD(fg,xefgSwapChainD3D12CreateContext);LOAD(fg,xefgSwapChainSetLatencyReduction);
        LOAD(fg,xefgSwapChainD3D12InitFromSwapChainDesc);LOAD(fg,xefgSwapChainD3D12GetSwapChainPtr);
        LOAD(fg,xefgSwapChainSetEnabled);LOAD(fg,xefgSwapChainSetPresentId);LOAD(fg,xefgSwapChainDestroy);
        LOAD(fg,xefgSwapChainD3D12TagFrameResource);LOAD(fg,xefgSwapChainTagFrameConstants);
        LOAD(fg,xefgSwapChainGetLastPresentStatus);
        LOAD(fg,xefgSwapChainD3D12GetInitializationParameters);LOAD(fg,xefgSwapChainSetNumInterpolatedFrames);
#undef LOAD
        auto check=[](int r,const char* step) {
            if(r<0) std::cerr<<"XeSS-FG "<<step<<" unavailable "<<r<<"\n";
            return r>=0;
        };
        if(!check(xefgSwapChainD3D12CreateContextApi(p.device,&context),"context") ||
           !check(xellD3D12CreateContextApi(p.device,&xell),"XeLL")) return nullptr;
        xell_sleep_params_t mode{};mode.bLowLatencyMode=1;
        if(!check(xellSetSleepModeApi(xell,&mode),"sleep") ||
           !check(xefgSwapChainSetLatencyReductionApi(context,xell),"latency")) return nullptr;
        xefg_swapchain_d3d12_init_params_t info{};
        info.uiMode=XEFG_SWAPCHAIN_UI_MODE_BACKBUFFER_HUDLESS;
        info.maxInterpolatedFrames=XEFG_SWAPCHAIN_USE_MAX_SUPPORTED_INTERPOLATED_FRAMES;
        if(!check(xefgSwapChainD3D12InitFromSwapChainDescApi(context,p.hwnd,&p.description,
                nullptr,p.queue,p.factory,&info),"swap chain")) return nullptr;
        if(!check(xefgSwapChainD3D12GetInitializationParametersApi(context,&info),"capabilities") ||
           !info.maxInterpolatedFrames) return nullptr;
        current=info.maxInterpolatedFrames;
        maximum=std::min(5u,current);
        std::cout<<"XeSS-FG maxExtra="<<maximum<<std::endl;
        IDXGISwapChain3* chain=nullptr;
        if(!check(xefgSwapChainD3D12GetSwapChainPtrApi(context,IID_PPV_ARGS(&chain)),"DXGI")) return nullptr;
        xefgSwapChainSetEnabledApi(context,0);
        return chain;
    }
    void release(bool) override {
        if(enabled) xefgSwapChainSetEnabledApi(context,0);
        enabled=false;reset=true;previous=0;
    }
    void mark(xell_latency_marker_type_t phase) {xellAddMarkerDataApi(xell,frame,phase);}
    void begin() override {
        ++frame;
        xellSleepApi(xell,frame);
        mark(XELL_SIMULATION_START);mark(XELL_INPUT_SAMPLE);
    }
    void submit() override {mark(XELL_SIMULATION_END);mark(XELL_RENDERSUBMIT_START);}
    void presenting() override {
        mark(XELL_RENDERSUBMIT_END);
        xefgSwapChainSetPresentIdApi(context,frame);
        mark(XELL_PRESENT_START);
    }
    void disable(Telemetry& t,int why) {
        release(false);
        t.caps.generators[4]=false;
        t.caps.reason=t.notes="XeSS 帧生成未能执行（"+std::to_string(why)+"），保留真实帧。";
        std::cerr<<"XeSS-FG disabled "<<why<<"\n";
    }
    bool ready(const Frame& f,const Scene& s,Telemetry& t) override {
        const auto& p=f.options;
        const bool request=p.frameGen==2 || (p.priority==2 && p.frameGen==0 && t.gpuTime>(enabled?4.8f:7.8f));
        const bool use=request && !p.vsync && s.active && t.caps.generators[4];
        const uint32_t extra=p.frameGen==2?std::min(maximum,uint32_t(p.multiplier-1)):1u;
        if(use && current!=extra) {
            const auto r=xefgSwapChainSetNumInterpolatedFramesApi(context,extra);
            if(r<0) {disable(t,r);return false;}
            current=extra;reset=true;
        }
        if(use!=enabled) {
            const auto r=xefgSwapChainSetEnabledApi(context,use);
            if(r<0) {disable(t,r);return false;}
            enabled=use;reset=true;
        }
        return enabled;
    }
    void encode(ID3D12GraphicsCommandList* list,Images in,const Scene& s,Telemetry& t) override {
        // The viewport may cover only the left side of the window. Both
        // output tags share that rect, depth and motion start at the origin.
        auto tag=[&](xefg_swapchain_resource_type_t type,ID3D12Resource* texture,bool input) {
            xefg_swapchain_d3d12_resource_data_t v{};
            v.type=type;v.validity=XEFG_SWAPCHAIN_RV_UNTIL_NEXT_PRESENT;
            v.pResource=texture;v.incomingState=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            if(input) v.resourceSize={uint(s.mode.width),uint(s.mode.height)};
            else {
                v.resourceBase={uint(s.viewport.x),uint(s.viewport.y)};
                v.resourceSize={uint(s.viewport.w),uint(s.viewport.h)};
            }
            const int r=xefgSwapChainD3D12TagFrameResourceApi(context,list,frame,&v);
            if(r<0) disable(t,r);
            return r>=0;
        };
        if(!tag(XEFG_SWAPCHAIN_RES_BACKBUFFER,nullptr,false) ||
           !tag(XEFG_SWAPCHAIN_RES_HUDLESS_COLOR,in.colour,false) ||
           !tag(XEFG_SWAPCHAIN_RES_DEPTH,in.depth,true) ||
           !tag(XEFG_SWAPCHAIN_RES_MOTION_VECTOR,in.velocity,true)) return;
        const auto& c=s.u.camera;
        const auto right=normalize({1,-1,0}),eye=normalize({1,1,.964f}),up=cross(right,eye);
        const float view[16]={
            right.x,up.x,-eye.x,0,right.y,up.y,-eye.y,0,
            right.z,up.z,-eye.z,0,0,0,3600.01f,1};
        const float projection[16]={2*std::sqrt(2.f)*c.z,0,0,0,
            0,2*std::sqrt(1+2*.482f*.482f)*c.w,0,0,0,0,1.f/7200,0,
            2*c.x-1,1-2*c.y,-.01f/7200,1};
        xefg_swapchain_frame_constant_data_t data{};
        std::memcpy(data.viewMatrix,view,sizeof(view));
        std::memcpy(data.projectionMatrix,projection,sizeof(projection));
        data.jitterOffsetX=s.u.temporal.x;data.jitterOffsetY=-s.u.temporal.y;
        data.motionVectorScaleX=1;data.motionVectorScaleY=1;
        data.resetHistory=reset || s.reset;
        const auto now=SDL_GetTicksNS();
        data.frameRenderTime=previous?std::clamp(float(now-previous)*.000001f,.5f,250.f):16.67f;
        previous=now;reset=false;
        auto r=xefgSwapChainTagFrameConstantsApi(context,frame,&data);
        if(r<0) disable(t,r);
    }
    void presented(Telemetry& t) override {
        mark(XELL_PRESENT_END);
        xefg_swapchain_present_status_t status{};
        const auto r=xefgSwapChainGetLastPresentStatusApi(context,&status);
        if(!enabled) return;
        if(r<0 || status.frameGenResult<0) {disable(t,r<0?r:status.frameGenResult);return;}
        if(status.isFrameGenEnabled && status.framesPresented>1)
            t.presented=int(status.framesPresented);
        t.generation=t.presented>1?"XeSS FG ×"+std::to_string(t.presented):"XeSS FG 待命";
    }
};
}
std::unique_ptr<FrameProvider> intelProvider() {return std::make_unique<XePresent>();}
}} // namespace gui::gfx
