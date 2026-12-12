#include "interpolation.hpp"
#include <ffx_api.h>
#include <ffx_api_loader.h>
#include <framegeneration/include/ffx_framegeneration.h>
#include <framegeneration/include/dx12/ffx_api_framegeneration_dx12.h>
#include <algorithm>
#include <atomic>
#include <iostream>

namespace gui { namespace gfx {
namespace {
// No async overlap: the render queue owns colour/depth/motion until Present.
// All APIs including presentation and teardown execute on the window thread.
struct FsrPresent final : FrameProvider {
    Library loader;
    ffxFunctions api{};
    ffxContext proxy=nullptr,context=nullptr;
    IDXGISwapChain4* chain=nullptr; // Owned by Direct until after release(true).
    ID3D12Device* device=nullptr;
    std::atomic<unsigned> additional{0},error{0};
    UINT64 serial=0,previous=0;
    bool enabled=false;
    ~FsrPresent() override {release(true);}
    IDXGISwapChain3* open(Presentation& p) override {
        if(!loader.open(sdkDirectory(L"amd"),L"amd_fidelityfx_loader_dx12.dll")) return nullptr;
        ffxLoadFunctions(&api,loader.dll);
        if(!api.CreateContext || !api.Configure || !api.DestroyContext || !api.Dispatch) return nullptr;
        device=p.device;
        ffxCreateContextDescFrameGenerationSwapChainVersionDX12 version{};
        version.header.type=FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_VERSION_DX12;
        version.version=FFX_FRAMEGENERATION_SWAPCHAIN_DX12_VERSION;
        ffxCreateContextDescFrameGenerationSwapChainForHwndDX12 info{};
        info.header.type=FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_FOR_HWND_DX12;
        info.header.pNext=&version.header;
        info.hwnd=p.hwnd;info.desc=&p.description;info.gameQueue=p.queue;
        info.dxgiFactory=p.factory;info.swapchain=&chain;
        auto r=api.CreateContext(&proxy,&info.header,nullptr);
        if(r || !chain) {
            std::cerr<<"FSR swap chain unavailable "<<int(r)<<"\n";
            release(true);
            return nullptr;
        }
        return chain;
    }
    void pause() {
        if(!context || !enabled) return;
        ffxConfigureDescFrameGeneration idle{};
        idle.header.type=FFX_API_CONFIGURE_DESC_TYPE_FRAMEGENERATION;
        idle.swapChain=chain;idle.frameGenerationEnabled=false;
        api.Configure(&context,&idle.header);
        enabled=false;additional=0;
    }
    void release(bool final) override {
        pause();
        if(context) {
            ffxDispatchDescFrameGenerationSwapChainWaitForPresentsDX12 wait{};
            wait.header.type=FFX_API_DISPATCH_DESC_TYPE_FRAMEGENERATIONSWAPCHAIN_WAIT_FOR_PRESENTS_DX12;
            api.Dispatch(&proxy,&wait.header);
            api.DestroyContext(&context,nullptr);context=nullptr;
        }
        if(final && proxy) {api.DestroyContext(&proxy,nullptr);proxy=nullptr;}
        previous=0;
    }
    void disable(Telemetry& t,unsigned code) {
        pause();t.caps.generators[3]=false;
        t.caps.reason=t.notes="FSR 帧生成不可用，已恢复真实帧输出（"+std::to_string(code)+"）。";
        std::cerr<<"FSR interpolation returned "<<code<<"\n";
    }
    bool ready(const Frame& f,const Scene& s,Telemetry& t) override {
        ++serial;
        if(auto failure=error.exchange(0)) disable(t,failure);
        const auto& p=f.options;
        const bool wanted=p.frameGen==2 || (p.priority==2 && p.frameGen==0 && t.gpuTime>(enabled?4.8f:7.8f));
        if(!t.caps.generators[3] || !s.active || !wanted || p.vsync) {
            pause();return false;
        }
        if(!context) {
            ffxCreateBackendDX12Desc backend{};
            backend.header.type=FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12;
            backend.device=device;
            ffxCreateContextDescFrameGenerationVersion version{};
            version.header.type=FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION_VERSION;
            version.header.pNext=&backend.header;
            version.version=FFX_FRAMEGENERATION_VERSION;
            ffxCreateContextDescFrameGeneration desc{};
            desc.header.type=FFX_API_CREATE_CONTEXT_DESC_TYPE_FRAMEGENERATION;
            desc.header.pNext=&version.header;
            desc.displaySize={UINT(f.outW),UINT(f.outH)};
            desc.maxRenderSize=desc.displaySize;
            desc.backBufferFormat=FFX_API_SURFACE_FORMAT_R8G8B8A8_UNORM;
            auto r=api.CreateContext(&context,&desc.header,nullptr);
            if(r) {disable(t,r);return false;}
        }
        return true;
    }
    static ffxReturnCode_t interpolate(ffxDispatchDescFrameGeneration* params,void* ptr) {
        auto& owner=*static_cast<FsrPresent*>(ptr);
        auto r=owner.api.Dispatch(&owner.context,&params->header);
        if(r) owner.error=unsigned(r);
        else owner.additional.fetch_add(params->numGeneratedFrames);
        return r;
    }
    void encode(ID3D12GraphicsCommandList* list,Images in,const Scene& s,Telemetry& t) override {
        const auto rect=s.viewport;
        ffxConfigureDescFrameGeneration conf{};
        conf.header.type=FFX_API_CONFIGURE_DESC_TYPE_FRAMEGENERATION;
        conf.swapChain=chain;conf.frameGenerationCallback=&interpolate;conf.frameGenerationCallbackUserContext=this;
        conf.frameGenerationEnabled=true;conf.frameID=serial;
        conf.generationRect={rect.x,rect.y,rect.w,rect.h};
        conf.HUDLessColor=ffxApiGetResourceDX12(in.colour,FFX_API_RESOURCE_STATE_PIXEL_READ);
        auto r=api.Configure(&context,&conf.header);
        if(r) {disable(t,r);return;}
        const auto now=SDL_GetTicksNS();
        ffxDispatchDescFrameGenerationPrepareV2 prep{};
        prep.header.type=FFX_API_DISPATCH_DESC_TYPE_FRAMEGENERATION_PREPARE_V2;
        prep.frameID=serial;prep.commandList=list;
        prep.renderSize={UINT(s.mode.width),UINT(s.mode.height)};
        prep.jitterOffset={s.u.temporal.x,s.u.temporal.y};
        prep.motionVectorScale={1,1};
        prep.frameTimeDelta=previous?std::clamp(float(now-previous)*1.e-6f,.5f,250.f):16.67f;
        previous=now;
        prep.reset=s.reset || !enabled;
        prep.cameraNear=.01f;prep.cameraFar=7200.01f;
        prep.cameraFovAngleVertical=1.04719755f;prep.viewSpaceToMetersFactor=.2f;
        prep.motionVectors=ffxApiGetResourceDX12(in.velocity,FFX_API_RESOURCE_STATE_PIXEL_READ);
        prep.depth=ffxApiGetResourceDX12(in.depth,FFX_API_RESOURCE_STATE_PIXEL_READ);
        const V3 eye=normalize({1,1,.964f}),right=normalize({1,-1,0}),up=cross(right,eye);
        const V3 forward=eye*(-1.f),position=eye*3600;
        std::memcpy(prep.cameraPosition,&position,sizeof(V3));
        std::memcpy(prep.cameraUp,&up,sizeof(V3));
        std::memcpy(prep.cameraRight,&right,sizeof(V3));
        std::memcpy(prep.cameraForward,&forward,sizeof(V3));
        enabled=true;
        r=api.Dispatch(&context,&prep.header);
        if(r) disable(t,r);
    }
    void presented(Telemetry& t) override {
        if(!enabled) return;
        // The SDK reports how many extra back buffers the interpolation
        // callback submitted. A desktop compositor may still drop a frame.
        t.presented=1+int(additional.exchange(0));
        t.generation=t.presented>1?"FSR FG ×"+std::to_string(t.presented):"FSR FG 待命";
    }
};
}
std::unique_ptr<FrameProvider> amdProvider() {return std::make_unique<FsrPresent>();}
}} // namespace gui::gfx
