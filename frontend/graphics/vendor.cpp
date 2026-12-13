#include "interpolation.hpp"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <iostream>

#ifdef MIMI_NV
#include <sl.h>
#include <sl_dlss.h>
#include <sl_dlss_g.h>
#include <sl_dlss_d.h>
#include <sl_reflex.h>
#include <sl_pcl.h>
#endif
#ifdef MIMI_AMD
#include <ffx_api.h>
#include <ffx_api_loader.h>
#include <dx12/ffx_api_dx12.h>
#include <upscalers/include/ffx_upscale.h>
#endif
#ifdef MIMI_INTEL
#include <xess/xess_d3d12.h>
#endif

namespace gui { namespace gfx {
namespace {
[[maybe_unused]] void fallback(Scene& scene,Telemetry& t,int code) {
    const int filter=scene.mode.filter;
    t.caps.filters[filter]=false;
    scene.mode.filter=1;
    t.notes+="组件返回 "+std::to_string(code)+"，已恢复本地时域重建。";
    t.caps.reason=t.notes;
    std::cerr<<"Reconstruction provider "<<filter<<" failed: "<<code<<"\n";
    scene.invalidate();
}
#ifdef MIMI_NV
using sl::Result;
constexpr sl::Result ok=sl::Result::eOk;
void identity(sl::float4x4& m) {
    m[0]={1,0,0,0};m[1]={0,1,0,0};m[2]={0,0,1,0};m[3]={0,0,0,1};
}
sl::Constants constants(const Scene& s) {
    using B=sl::Boolean;
    sl::Constants c{};
    auto& u=s.u;
    identity(c.cameraViewToClip);identity(c.clipToCameraView);
    identity(c.clipToPrevClip);identity(c.prevClipToClip);
    identity(c.clipToLensClip);
    const auto& a=u.camera; const auto& b=u.oldCamera;
    // Derive the orthographic projection and the reprojection matrices from
    // the actual camera, including the paper panel's offset, but no jitter.
    const float sx=2*std::sqrt(2.f)*a.z,sy=2*std::sqrt(1+2*.482f*.482f)*a.w;
    auto& m=c.cameraViewToClip;
    m[0].x=sx;m[1].y=sy;m[2].z=1.f/7200;
    m[3]={2*a.x-1,1-2*a.y,-.01f/7200,1};
    auto& inv=c.clipToCameraView;
    inv[0].x=1/sx;inv[1].y=1/sy;inv[2].z=7200;
    inv[3]={-m[3].x/sx,-m[3].y/sy,.01f,1};
    const float rx=b.z/a.z,ry=b.w/a.w;
    const float dx=(2*b.x-1)-rx*(2*a.x-1),dy=(1-2*b.y)-ry*(1-2*a.y);
    c.clipToPrevClip[0].x=rx;c.clipToPrevClip[1].y=ry;c.clipToPrevClip[3]={dx,dy,0,1};
    c.prevClipToClip[0].x=1/rx;c.prevClipToClip[1].y=1/ry;c.prevClipToClip[3]={-dx/rx,-dy/ry,0,1};
    c.jitterOffset={u.temporal.x,u.temporal.y};
    c.mvecScale={1/u.size.x,1/u.size.y};
    c.cameraPinholeOffset={0,0};
    const V3 eye=normalize({1,1,.964f}),right=normalize({1,-1,0}),up=cross(right,eye);
    c.cameraPos={eye.x*3600,eye.y*3600,eye.z*3600};
    c.cameraRight={right.x,right.y,0};c.cameraUp={up.x,up.y,up.z};
    c.cameraFwd={-eye.x,-eye.y,-eye.z};c.cameraNear=.01f;c.cameraFar=7200.01f;
    c.cameraFOV=1.04719755f;c.cameraAspectRatio=u.size.z/u.size.w;
    c.cameraMotionIncluded=B::eTrue;c.motionVectors3D=B::eFalse;c.depthInverted=B::eFalse;
    c.orthographicProjection=B::eTrue;c.reset=s.reset?B::eTrue:B::eFalse;
    return c;
}
// Streamline has a process-global engine context. A second local save
// inspection window must not replace or shut down the first window's device.
struct StreamlineLease {
    static inline std::atomic_flag busy=ATOMIC_FLAG_INIT;
    bool owner=!busy.test_and_set();
    ~StreamlineLease() { if(owner) busy.clear(); }
};
struct Nvidia {
    StreamlineLease lease;
    Library lib;
    std::wstring path=sdkDirectory(L"nvidia");
    const wchar_t* search=path.c_str();
    bool ready=false,reflex=false;
    // Frame generation belongs to viewport 0 even when the secondary
    // reconstruction context handles the expanded desk.
    sl::ViewportHandle view{0};
    uint resolveIndex=0;
    sl::FrameToken* token=nullptr;
    sl::DLSSOptions options;
    uint serial=0;
    bool proxyActive=false,generation=false,finishing=false;
    uint minDimension=0;
    sl::DLSSGOptions generationOptions;
    sl::DLSSGState state;
    SL_FUN_DECL(slInit);SL_FUN_DECL(slShutdown);SL_FUN_DECL(slSetD3DDevice);
    SL_FUN_DECL(slSetTagForFrame);SL_FUN_DECL(slGetNewFrameToken);
    SL_FUN_DECL(slUpgradeInterface);SL_FUN_DECL(slEvaluateFeature);SL_FUN_DECL(slFreeResources);
    SL_FUN_DECL(slIsFeatureSupported);SL_FUN_DECL(slSetConstants);SL_FUN_DECL(slGetFeatureFunction);
    SL_FUN_DECL(slDLSSGetOptimalSettings);SL_FUN_DECL(slDLSSSetOptions);
    SL_FUN_DECL(slReflexSetOptions);SL_FUN_DECL(slReflexSleep);SL_FUN_DECL(slPCLSetMarker);
    SL_FUN_DECL(slDLSSDSetOptions);SL_FUN_DECL(slDLSSDGetOptimalSettings);
    int lastW=0,lastH=0,lastMode=0,renderW=0,renderH=0;
    bool lastRR=false,lowLatency=true;
    SL_FUN_DECL(slDLSSGGetState);SL_FUN_DECL(slDLSSGSetOptions);
    Nvidia() {
        // Streamline must see every Present. Never load it when a test
        // explicitly gives ownership of presentation to another provider.
        const char* mode=SDL_getenv("MIMI_FRAME_PROVIDER");
        if(mode && (!std::strcmp(mode,"fsr") || !std::strcmp(mode,"xess") || !std::strcmp(mode,"off"))) return;
        if(!lease.owner || !lib.open(path,L"sl.interposer.dll")) return;
#define IMPORT(fn) if(!lib.load(#fn,fn)) return
        IMPORT(slInit);IMPORT(slShutdown);IMPORT(slSetD3DDevice);IMPORT(slSetTagForFrame);
        IMPORT(slGetNewFrameToken);IMPORT(slUpgradeInterface);IMPORT(slEvaluateFeature);IMPORT(slFreeResources);
        IMPORT(slIsFeatureSupported);IMPORT(slSetConstants);IMPORT(slGetFeatureFunction);
#undef IMPORT
        sl::Preferences p{};
        p.pathsToPlugins=&search;p.numPathsToPlugins=1;
        p.engine=sl::EngineType::eCustom;p.engineVersion="0.4.0";
        p.projectId="88e4dc9c-67bf-470c-bd7c-aad09946d749";
        p.renderAPI=sl::RenderAPI::eD3D12;
        p.logLevel=sl::LogLevel::eOff;
        if(SDL_GetHintBoolean("MIMI_GRAPHICS_LOG",false)) {
            p.logLevel=sl::LogLevel::eDefault;
            p.logMessageCallback=[](sl::LogType,const char* msg){std::cerr<<msg<<"\n";};
        }
        p.flags=sl::PreferenceFlags::eUseManualHooking|sl::PreferenceFlags::eDisableCLStateTracking|
            sl::PreferenceFlags::eUseFrameBasedResourceTagging;
        static const sl::Feature features[]={sl::kFeatureDLSS,sl::kFeatureReflex,sl::kFeaturePCL,sl::kFeatureDLSS_G,sl::kFeatureDLSS_RR};
        p.featuresToLoad=features;p.numFeaturesToLoad=UINT(std::size(features));
        auto result=slInit(p,sl::kSDKVersion);
        ready=result==ok;
        if(!ready) std::cerr<<"Streamline init: "<<int(result)<<"\n";
    }
    ~Nvidia() {if(ready) slShutdown();}
    template<typename F> bool lookup(sl::Feature which,const char* name,F*& fn) {
        void* ptr=nullptr;
        if(slGetFeatureFunction(which,name,ptr)!=ok || !ptr) return false;
        std::memcpy(&fn,&ptr,sizeof(ptr));return true;
    }
    void attach(ID3D12Device* device,DXGI_ADAPTER_DESC1& gpu,GraphicsCapabilities& caps) {
        if(!ready) return;
        if(gpu.VendorId!=0x10de || slSetD3DDevice(device)!=ok) {
            slShutdown();ready=false;
            return;
        }
        sl::AdapterInfo adapter{};
        adapter.deviceLUID=reinterpret_cast<uint8_t*>(&gpu.AdapterLuid);
        adapter.deviceLUIDSizeInBytes=sizeof(LUID);
#define FEATURE(feature,fn) lookup(sl::feature,#fn,fn)
        caps.filters[2]=slIsFeatureSupported(sl::kFeatureDLSS,adapter)==ok &&
            FEATURE(kFeatureDLSS,slDLSSGetOptimalSettings) && FEATURE(kFeatureDLSS,slDLSSSetOptions);
        caps.reconstruction=caps.filters[2] && slIsFeatureSupported(sl::kFeatureDLSS_RR,adapter)==ok &&
            FEATURE(kFeatureDLSS_RR,slDLSSDSetOptions) && FEATURE(kFeatureDLSS_RR,slDLSSDGetOptimalSettings);
        if(slIsFeatureSupported(sl::kFeatureReflex,adapter)==ok &&
            FEATURE(kFeatureReflex,slReflexSetOptions) && FEATURE(kFeatureReflex,slReflexSleep)
            && FEATURE(kFeaturePCL,slPCLSetMarker)) {
            sl::ReflexOptions settings{};
            settings.mode=sl::ReflexMode::eLowLatency;
            caps.reflex=reflex=slReflexSetOptions(settings)==ok;
        }
        if(reflex && slIsFeatureSupported(sl::kFeatureDLSS_G,adapter)==ok) {
            FEATURE(kFeatureDLSS_G,slDLSSGSetOptions);
            FEATURE(kFeatureDLSS_G,slDLSSGGetState);
        }
#undef FEATURE
        std::cout<<"Streamline DLSS="<<caps.filters[2]<<" Reflex="<<reflex<<"\n";
    }
    bool generating(const Frame& f,const Scene& scene,Telemetry& t) {
        if(!proxyActive || !slDLSSGGetState || !slDLSSGSetOptions || !token) return false;
        const auto& m=scene.mode;
        if(!minDimension) {
            const auto r=slDLSSGGetState(view,state,nullptr);
            if(r!=ok || !state.numFramesToGenerateMax) return false;
            t.caps.generators[2]=true;
            t.caps.maxMultiplier=int(std::min(5u,state.numFramesToGenerateMax))+1;
            minDimension=std::max(1u,state.minWidthOrHeight);
            std::cout<<"DLSS-G minimum="<<minDimension<<" maxExtra="<<state.numFramesToGenerateMax<<std::endl;
        }
        const auto& p=f.options;
        bool use=scene.active && lowLatency && p.frameGen!=1 && !p.vsync &&
            (p.frameGen==2 || (p.priority==2 && t.gpuTime>(generation?4.8f:7.8f)));
        if(use && uint(std::min(m.outW,m.outH))<minDimension) {
            t.notes+="帧生成需要沙盘短边至少 "+std::to_string(minDimension)+" 像素。";use=false;
        }
        if(p.vsync && p.frameGen==2) t.notes+="开启帧生成前请关闭垂直同步。";
        finishing=generation && !use && scene.active;
        const uint extra=p.frameGen==2?uint(std::min(p.multiplier,t.caps.maxMultiplier)-1):1u;
        if(use!=generation || (use && (scene.reallocate || generationOptions.numFramesToGenerate!=extra))) {
            generationOptions.numFramesToGenerate=extra;
            generationOptions.mode=use?sl::DLSSGMode::eOn:sl::DLSSGMode::eOff;
            generationOptions.numBackBuffers=3;
            generationOptions.mvecDepthWidth=m.width;generationOptions.mvecDepthHeight=m.height;
            generationOptions.colorWidth=m.outW;generationOptions.colorHeight=m.outH;
            generationOptions.colorBufferFormat=DXGI_FORMAT_R8G8B8A8_UNORM;
            generationOptions.mvecBufferFormat=DXGI_FORMAT_R16G16_FLOAT;
            generationOptions.depthBufferFormat=DXGI_FORMAT_R32_FLOAT;
            generationOptions.hudLessBufferFormat=DXGI_FORMAT_R8G8B8A8_UNORM;
            generationOptions.uiBufferFormat=DXGI_FORMAT_R8G8B8A8_UNORM;
            generationOptions.enableUserInterfaceRecomposition=sl::Boolean::eTrue;
            auto result=slDLSSGSetOptions(view,generationOptions);
            generation=use && result==ok;
            if(result!=ok) {
                t.notes+="帧生成不可用 "+std::to_string(int(result));
                t.caps.generators[2]=false;
            }
        }
        return generation || finishing;
    }
    void tag(ID3D12GraphicsCommandList* cl,Images image,const Scene& s,Telemetry& t) {
        if((!generation && !finishing) || !token) return;
        const SDL_Rect area=s.viewport;
        const sl::Extent viewport={UINT(area.y),UINT(area.x),UINT(area.w),UINT(area.h)};
        const sl::Extent full={0,0,UINT(area.w),UINT(area.h)};
        const sl::Extent input={0,0,UINT(s.mode.width),UINT(s.mode.height)};
        const auto stateAtPresent=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        sl::Resource z{sl::ResourceType::eTex2d,image.depth,stateAtPresent};
        sl::Resource mv{sl::ResourceType::eTex2d,image.velocity,stateAtPresent};
        sl::Resource hudless{sl::ResourceType::eTex2d,image.colour,stateAtPresent};
        sl::Resource ui{sl::ResourceType::eTex2d,image.output,stateAtPresent};
        sl::Resource buffer{sl::ResourceType::eTex2d,image.backbuffer,D3D12_RESOURCE_STATE_PRESENT};
        sl::ResourceTag tags[]={
            {&buffer,sl::kBufferTypeBackbuffer,sl::eValidUntilPresent,&viewport},
            {&z,sl::kBufferTypeDepth,sl::eValidUntilPresent,&input},
            {&mv,sl::kBufferTypeMotionVectors,sl::eValidUntilPresent,&input},
            {&hudless,sl::kBufferTypeHUDLessColor,sl::eValidUntilPresent,&full},
            {&ui,sl::kBufferTypeUIColorAndAlpha,sl::eValidUntilPresent,&full}};
        auto r=s.mode.filter==2 && !resolveIndex?ok:slSetConstants(constants(s),*token,view);
        if(r==ok) r=slSetTagForFrame(*token,view,tags,UINT(std::size(tags)),cl);
        if(r!=ok) t.notes+="DLSS-G 标记失败 "+std::to_string(int(r));
    }
    void start() {
        if(!ready || !slDLSSSetOptions) return;
        ++serial;
        if(slGetNewFrameToken(token,&serial)!=ok) {token=nullptr;return;}
        if(reflex) {
            if(lowLatency) slReflexSleep(*token);
            marker(sl::PCLMarker::eSimulationStart);
        }
    }
    void marker(sl::PCLMarker m) {if(reflex && token) slPCLSetMarker(m,*token);}
    void plan(Scene& s,Telemetry& t) {
        auto& m=s.mode;
        const sl::DLSSMode modes[]={sl::DLSSMode::eOff,sl::DLSSMode::eUltraPerformance,
            sl::DLSSMode::eMaxPerformance,sl::DLSSMode::eBalanced,sl::DLSSMode::eMaxQuality,sl::DLSSMode::eDLAA};
        options.mode=modes[m.upscale];
        options.outputWidth=m.outW;options.outputHeight=m.outH;
        options.useAutoExposure=sl::Boolean::eTrue;
        if(lastW==m.outW && lastH==m.outH && lastMode==m.upscale && lastRR==m.guided) {
            m.width=renderW;m.height=renderH;return;
        }
        uint w=0,h=0;
        if(m.guided) {
            sl::DLSSDOptions rr{};
            rr.mode=options.mode;rr.outputWidth=m.outW;rr.outputHeight=m.outH;
            rr.normalRoughnessMode=sl::DLSSDNormalRoughnessMode::ePacked;
            sl::DLSSDOptimalSettings chosen{};
            if(slDLSSDGetOptimalSettings && slDLSSDGetOptimalSettings(rr,chosen)==ok &&
                chosen.optimalRenderWidth && chosen.optimalRenderHeight) {
                w=chosen.optimalRenderWidth;h=chosen.optimalRenderHeight;
            } else {
                m.guided=false;t.notes+="本次尺寸不支持光线重建，已保留 DLSS 档位。";
            }
        }
        if(!m.guided) {
            sl::DLSSOptimalSettings settings{};
            if(slDLSSGetOptimalSettings(options,settings)==ok) {
                w=settings.optimalRenderWidth;h=settings.optimalRenderHeight;
            }
        }
        if(!w || !h || w>uint(m.outW) || h>uint(m.outH) ||
            (m.upscale==5 && (w!=uint(m.outW) || h!=uint(m.outH)))) {
            t.notes+="DLSS 未返回可用的渲染尺寸，本次采用原生 TAA。";
            m.guided=false;m.filter=1;m.upscale=5;m.width=m.outW;m.height=m.outH;return;
        }
        lastW=m.outW;lastH=m.outH;lastMode=m.upscale;lastRR=m.guided;
        renderW=m.width=int(w);renderH=m.height=int(h);
    }
    void latency(const Scene& scene,Telemetry& t) {
        if(!reflex) return;
        const bool enable=scene.resolved.latency!=1 || scene.resolved.frameGen==2;
        if(enable==lowLatency) return;
        sl::ReflexOptions settings{};
        settings.mode=enable?sl::ReflexMode::eLowLatency:sl::ReflexMode::eOff;
        if(slReflexSetOptions(settings)==ok) lowLatency=enable;
        else t.notes+="Reflex 设置未生效。";
    }
    int configure(Scene& s,Telemetry& stats) {
        const sl::ViewportHandle viewport{resolveIndex};
        Result code=slDLSSSetOptions(viewport,options);
        if(code!=ok || !slDLSSDSetOptions) return int(code);
        sl::DLSSDOptions rr{};
        rr.mode=s.mode.guided?options.mode:sl::DLSSMode::eOff;
        rr.outputWidth=options.outputWidth;rr.outputHeight=options.outputHeight;
        rr.normalRoughnessMode=sl::DLSSDNormalRoughnessMode::ePacked;
        const V3 front=normalize({-1,-1,-.964f}),right=normalize({1,-1,0}),up=cross(front,right);
        auto& m=rr.worldToCameraView;auto& inv=rr.cameraViewToWorld;
        m[0]={right.x,up.x,front.x,0};
        m[1]={right.y,up.y,front.y,0};
        m[2]={right.z,up.z,front.z,0};
        m[3]={0,0,3600.01f,1};
        inv[0]={right.x,right.y,right.z,0};
        inv[1]={up.x,up.y,up.z,0};
        inv[2]={front.x,front.y,front.z,0};
        inv[3]={-3600.01f*front.x,-3600.01f*front.y,-3600.01f*front.z,1};
        code=slDLSSDSetOptions(viewport,rr);
        if(code!=ok && s.mode.guided) {
            stats.caps.reconstruction=false;
            stats.notes="光线重建不可用 "+std::to_string(int(code));
            s.mode.guided=false;
        }
        return 0;
    }
    int run(ID3D12GraphicsCommandList* cl,Images image,const Scene& s) {
        if(!token) return -1;
        const sl::ViewportHandle viewport{resolveIndex};
        sl::Resource colour{sl::ResourceType::eTex2d,image.colour,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
        sl::Resource depth{sl::ResourceType::eTex2d,image.depth,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
        sl::Resource velocity{sl::ResourceType::eTex2d,image.velocity,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
        sl::Resource output{sl::ResourceType::eTex2d,image.output,D3D12_RESOURCE_STATE_UNORDERED_ACCESS};
        sl::ResourceTag tags[]={
            {&colour,sl::kBufferTypeScalingInputColor,sl::eValidUntilEvaluate},
            {&depth,sl::kBufferTypeDepth,sl::eValidUntilEvaluate},
            {&velocity,sl::kBufferTypeMotionVectors,sl::eValidUntilEvaluate},
            {&output,sl::kBufferTypeScalingOutputColor,sl::eValidUntilEvaluate}};
        Result r=slSetConstants(constants(s),*token,viewport);
        if(r==ok) r=slSetTagForFrame(*token,viewport,tags,UINT(std::size(tags)),cl);
        const sl::BaseStructure* inputs[]={&viewport};
        sl::Resource guides[4]{};
        if(s.mode.guided && r==ok) {
            for(int k=0;k<4;++k) {
                guides[k].type=sl::ResourceType::eTex2d;guides[k].native=image.guides[k];
                guides[k].state=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
            }
            sl::ResourceTag g[]={
                {&guides[0],sl::kBufferTypeAlbedo,sl::eValidUntilEvaluate},
                {&guides[1],sl::kBufferTypeSpecularAlbedo,sl::eValidUntilEvaluate},
                {&guides[2],sl::kBufferTypeNormalRoughness,sl::eValidUntilEvaluate},
                {&guides[3],sl::kBufferTypeSpecularHitDistance,sl::eValidUntilEvaluate}};
            r=slSetTagForFrame(*token,viewport,g,4,cl);
        }
        if(r==ok) r=slEvaluateFeature(s.mode.guided?sl::kFeatureDLSS_RR:sl::kFeatureDLSS,*token,inputs,1,cl);
        return int(r);
    }
};
#endif

#ifdef MIMI_AMD
struct Amd {
    Library loader;
    ffxFunctions api{};
    ffxContext contexts[2]{};
    int index=0;
    bool init() {
        if(!loader.open(sdkDirectory(L"amd"),L"amd_fidelityfx_loader_dx12.dll")) return false;
        ffxLoadFunctions(&api,loader.dll);
        return api.CreateContext && api.DestroyContext && api.Dispatch;
    }
    void close(int i) {if(contexts[i]) api.DestroyContext(&contexts[i],nullptr);contexts[i]=nullptr;}
    ~Amd() {close(0);close(1);}
    int configure(ID3D12Device* device,UINT width,UINT height) {
        close(index);
        ffxCreateBackendDX12Desc d3d{};
        d3d.header.type=FFX_API_CREATE_CONTEXT_DESC_TYPE_BACKEND_DX12;
        d3d.device=device;
        ffxCreateContextDescUpscaleVersion version{};
        version.header.type=FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE_VERSION;
        version.version=FFX_UPSCALER_VERSION;
        d3d.header.pNext=&version.header;
        ffxCreateContextDescUpscale desc{};
        desc.header.type=FFX_API_CREATE_CONTEXT_DESC_TYPE_UPSCALE;
        desc.header.pNext=&d3d.header;
        desc.flags=FFX_UPSCALE_ENABLE_HIGH_DYNAMIC_RANGE|FFX_UPSCALE_ENABLE_AUTO_EXPOSURE;
        desc.maxRenderSize={width,height};desc.maxUpscaleSize={width,height};
        return int(api.CreateContext(&contexts[index],&desc.header,nullptr));
    }
    int run(ID3D12GraphicsCommandList* cl,Images image,const Scene& s,float dt) {
        ffxDispatchDescUpscale pass{};
        pass.header.type=FFX_API_DISPATCH_DESC_TYPE_UPSCALE;
        pass.commandList=cl;
        pass.color=ffxApiGetResourceDX12(image.colour);
        pass.depth=ffxApiGetResourceDX12(image.depth);
        pass.motionVectors=ffxApiGetResourceDX12(image.velocity);
        pass.output=ffxApiGetResourceDX12(image.output,FFX_API_RESOURCE_STATE_UNORDERED_ACCESS);
        pass.jitterOffset={s.u.temporal.x,s.u.temporal.y};
        pass.motionVectorScale={1.f,1.f};
        pass.renderSize={UINT(s.mode.width),UINT(s.mode.height)};
        pass.upscaleSize={UINT(s.mode.outW),UINT(s.mode.outH)};
        pass.frameTimeDelta=dt;pass.preExposure=1;
        pass.reset=s.reset;
        pass.cameraNear=.01f;pass.cameraFar=7200.01f;
        pass.cameraFovAngleVertical=1.0472f;pass.viewSpaceToMetersFactor=.2f;
        return int(api.Dispatch(&contexts[index],&pass.header));
    }
};
#endif
#ifdef MIMI_INTEL
struct Intel {
    Library library;
    decltype(&xessD3D12CreateContext) create=nullptr;
    decltype(&xessGetInputResolution) resolution=nullptr;
    decltype(&xessD3D12Init) initialize=nullptr;
    decltype(&xessD3D12Execute) execute=nullptr;
    decltype(&xessDestroyContext) destroy=nullptr;
    xess_context_handle_t contexts[2]{};
    int index=0;
    xess_d3d12_init_params_t settings{};
    bool init(ID3D12Device* device) {
        if(!library.open(sdkDirectory(L"intel"),L"libxess.dll") ||
           !library.load("xessD3D12CreateContext",create) || !library.load("xessGetInputResolution",resolution) ||
           !library.load("xessD3D12Init",initialize) || !library.load("xessD3D12Execute",execute) ||
           !library.load("xessDestroyContext",destroy)) return false;
        return ensure(device,0);
    }
    bool ensure(ID3D12Device* device,int i) {
        return contexts[i] || (create(device,&contexts[i])>=0 && contexts[i]);
    }
    void close(int i) {if(contexts[i]) destroy(contexts[i]);contexts[i]=nullptr;}
    ~Intel() {close(0);close(1);}
    int configure(ID3D12Device* device) {
        if(!ensure(device,index)) return -1;
        return std::min(0,int(initialize(contexts[index],&settings)));
    }
    void plan(ID3D12Device* device,Scene& s,Telemetry& t) {
        if(!ensure(device,index)) {fallback(s,t,-1);return;}
        auto& m=s.mode;
        settings.outputResolution={UINT(m.outW),UINT(m.outH)};
        const xess_quality_settings_t qualities[]={XESS_QUALITY_SETTING_AA,XESS_QUALITY_SETTING_ULTRA_PERFORMANCE,
            XESS_QUALITY_SETTING_PERFORMANCE,XESS_QUALITY_SETTING_BALANCED,XESS_QUALITY_SETTING_QUALITY,XESS_QUALITY_SETTING_AA};
        settings.qualitySetting=qualities[m.upscale];
        settings.initFlags=XESS_INIT_FLAG_ENABLE_AUTOEXPOSURE;
        xess_2d_t size{};
        auto result=resolution(contexts[index],&settings.outputResolution,settings.qualitySetting,&size);
        if(result<0 || !size.x || !size.y) {fallback(s,t,int(result));return;}
        m.width=int(size.x);m.height=int(size.y);
    }
    int run(ID3D12GraphicsCommandList* cl,Images image,const Scene& s) {
        xess_d3d12_execute_params_t data{};
        data.pColorTexture=image.colour;data.pVelocityTexture=image.velocity;
        data.pDepthTexture=image.depth;data.pOutputTexture=image.output;
        data.jitterOffsetX=s.u.temporal.x;data.jitterOffsetY=-s.u.temporal.y;
        data.exposureScale=1;data.resetHistory=s.reset;
        data.inputWidth=s.mode.width;data.inputHeight=s.mode.height;
        return std::min(0,int(execute(contexts[index],cl,&data)));
    }
};
#endif
} // namespace
struct Vendor::Impl {
    ID3D12Device* device=nullptr;
    int provider=0;
    std::unique_ptr<FrameProvider> other;
    UINT64 previous=0;
#ifdef MIMI_NV
    Nvidia nv;
#endif
#ifdef MIMI_AMD
    Amd amd;
#endif
#ifdef MIMI_INTEL
    Intel intel;
#endif
    int current=0;
    Technique shape[2]{};
    void select(int i) {
        current=i;
#ifdef MIMI_NV
        nv.resolveIndex=uint(i);
#endif
#ifdef MIMI_AMD
        amd.index=i;
#endif
#ifdef MIMI_INTEL
        intel.index=i;
#endif
    }
    void close(int i) {
        const auto& m=shape[i];
        if(m.filter==1) return;
#ifdef MIMI_NV
        if(m.filter==2)
            nv.slFreeResources(m.guided?sl::kFeatureDLSS_RR:sl::kFeatureDLSS,sl::ViewportHandle{i});
#endif
#ifdef MIMI_AMD
        if(m.filter==3) amd.close(i);
#endif
#ifdef MIMI_INTEL
        if(m.filter==4) intel.close(i);
#endif
        shape[i]={};
    }
};
Vendor::Vendor():impl(new Impl()) {}
Vendor::~Vendor() {
    const bool log=SDL_GetHintBoolean("MIMI_GRAPHICS_LOG",false);
    if(log) std::cerr<<"Exit · frame provider\n";
    impl->other.reset();
    if(log) std::cerr<<"Exit · reconstruction libraries\n";
    impl.reset();
    if(log) std::cerr<<"Exit · SDKs released\n";
}
void Vendor::attach(ID3D12Device* gpu,DXGI_ADAPTER_DESC1& info,Telemetry& t) {
    impl->device=gpu;
    t.caps.preferredFilter=info.VendorId==0x10de?2:info.VendorId==0x8086?4:3;
    // This override is for local cross-vendor QA only. It never changes the
    // adapter or forces a capability bit when an SDK declines the device.
    const char* name=SDL_getenv("MIMI_FRAME_PROVIDER");
    impl->provider=info.VendorId==0x1002?3:info.VendorId==0x8086?4:info.VendorId==0x10de?2:0;
    if(name) {
        if(!std::strcmp(name,"fsr")) impl->provider=3;
        else if(!std::strcmp(name,"xess")) impl->provider=4;
        else if(!std::strcmp(name,"off")) impl->provider=0;
    }
#ifdef MIMI_NV
    impl->nv.attach(gpu,info,t.caps);
#endif
#ifdef MIMI_AMD
    t.caps.filters[3]=impl->amd.init();
#endif
#ifdef MIMI_INTEL
    t.caps.filters[4]=impl->intel.init(gpu);
#endif
}
void Vendor::attachPresentation(IDXGIFactory4*& factory,ID3D12Device*& device) {
    (void)factory;(void)device;
#ifdef MIMI_NV
    auto& nv=impl->nv;
    if(impl->provider!=2 || !nv.ready || !nv.slDLSSSetOptions) return;
    void* proxy=device;
    if(nv.slUpgradeInterface(&proxy)!=ok || !proxy) return;
    device=static_cast<ID3D12Device*>(proxy);
    proxy=factory;
    if(nv.slUpgradeInterface(&proxy)!=ok || !proxy) return;
    factory=static_cast<IDXGIFactory4*>(proxy);
    nv.proxyActive=true;
#endif
}
IDXGISwapChain3* Vendor::swapchain(ID3D12CommandQueue* queue,IDXGIFactory4* factory,
                                    HWND hwnd,DXGI_SWAP_CHAIN_DESC1 desc,Telemetry& stats) {
    Presentation p{impl->device,queue,factory,hwnd,desc};
#ifdef MIMI_AMD
    if(impl->provider==3) impl->other=amdProvider();
#endif
#ifdef MIMI_INTEL
    if(impl->provider==4) impl->other=intelProvider();
#endif
    if(!impl->other) return nullptr;
    auto* chain=impl->other->open(p);
    if(chain) {
        stats.caps.generators[impl->provider]=true;
        stats.caps.maxMultiplier=impl->other->maxMultiplier();
    }
    else {
        stats.caps.reason=impl->provider==3?"此设备未能启动 FSR 帧生成。":"此设备未能启动 XeSS 帧生成。";
        impl->other.reset();
    }
    return chain;
}
bool Vendor::fullFrame() const {return bool(impl->other);}
bool Vendor::usesProxy() const {
#ifdef MIMI_NV
    if(impl->nv.proxyActive) return true;
#endif
    return bool(impl->other);
}
void Vendor::release(bool final) {
    if(impl->other) impl->other->release(final);
}
void Vendor::frameStart() {
    if(impl->other) impl->other->begin();
#ifdef MIMI_NV
    impl->nv.start();
#endif
}
void Vendor::submission() {
    if(impl->other) impl->other->submit();
#ifdef MIMI_NV
    impl->nv.marker(sl::PCLMarker::eSimulationEnd);
    impl->nv.marker(sl::PCLMarker::eRenderSubmitStart);
#endif
}
void Vendor::extent(ID3D12GraphicsCommandList* cl,ID3D12Resource* surface,int w,int h) {
#ifdef MIMI_NV
    auto& n=impl->nv;
    if(!n.token || !n.proxyActive || !n.minDimension) return;
    const sl::Extent full{0,0,UINT(w),UINT(h)};
    sl::Resource buffer{sl::ResourceType::eTex2d,surface,D3D12_RESOURCE_STATE_PRESENT};
    sl::ResourceTag tag{&buffer,sl::kBufferTypeBackbuffer,sl::eValidUntilPresent,&full};
    n.slSetTagForFrame(*n.token,n.view,&tag,1,cl);
#else
    (void)cl;(void)surface;(void)w;(void)h;
#endif
}
void Vendor::beforePresent() {
    if(impl->other) impl->other->presenting();
#ifdef MIMI_NV
    impl->nv.marker(sl::PCLMarker::eRenderSubmitEnd);
    impl->nv.marker(sl::PCLMarker::ePresentStart);
#endif
}
void Vendor::afterPresent(Telemetry& t) {
    t.generation="关";
    t.presented=1;
    if(impl->other) impl->other->presented(t);
#ifdef MIMI_NV
    auto& nv=impl->nv;
    nv.marker(sl::PCLMarker::ePresentEnd);
    if(nv.generation) {
        auto& st=nv.state;
        auto r=nv.slDLSSGGetState(nv.view,st,&nv.generationOptions);
        if(r==ok && st.status==sl::DLSSGStatus::eOk && st.numFramesActuallyPresented>1) {
            t.presented=int(st.numFramesActuallyPresented);
            t.generation="DLSS-G ×"+std::to_string(t.presented);
        } else {
            t.generation="DLSS-G 待命";
            t.notes+="DLSS-G 状态 "+std::to_string(int(st.status))+"，已显示 "+std::to_string(st.numFramesActuallyPresented)+" 帧";
        }
    }
#endif
}
bool Vendor::generating(const Frame& f,const Scene& scene,Telemetry& t) {
    if(impl->other) return impl->other->ready(f,scene,t);
#ifdef MIMI_NV
    return impl->nv.generating(f,scene,t);
#else
    (void)f;(void)scene;(void)t;return false;
#endif
}
void Vendor::tag(ID3D12GraphicsCommandList* list,Images image,const Scene& scene,Telemetry& t) {
    if(impl->other) {impl->other->encode(list,image,scene,t);return;}
#ifdef MIMI_NV
    impl->nv.tag(list,image,scene,t);
#else
    (void)list;(void)image;(void)scene;(void)t;
#endif
}
void Vendor::plan(Scene& scene,Telemetry& stats) {
    if(!scene.active) return;
    (void)stats;
#ifdef MIMI_NV
    impl->nv.latency(scene,stats);
    if(scene.mode.filter==2) impl->nv.plan(scene,stats);
#endif
#ifdef MIMI_INTEL
    if(scene.mode.filter==4) impl->intel.plan(impl->device,scene,stats);
#endif
}
bool Vendor::hasSpare() const {return impl->shape[1-impl->current].filter>1;}
void Vendor::discardSpare() {impl->close(1-impl->current);}
bool Vendor::resume(const Technique& request) {
    const int other=1-impl->current;
    if(!impl->shape[other].sameReconstruction(request)) return false;
    // The new camera is a cut. Constants and reset flags are still sent on
    // every dispatch, so no old colour or motion history crosses that cut.
    impl->select(other);
    return true;
}
void Vendor::configure(Scene& scene,Telemetry& t,bool keepPrevious) {
    auto& p=*impl;
    const auto& m=scene.mode;
    discardSpare();
    if(keepPrevious && p.shape[p.current].filter==m.filter) p.select(1-p.current);
    else p.close(p.current);
    if(m.filter==1) return;
    auto create=[&]() -> int {
#ifdef MIMI_NV
        if(m.filter==2) return p.nv.configure(scene,t);
#endif
#ifdef MIMI_AMD
        if(m.filter==3) return p.amd.configure(p.device,m.outW,m.outH);
#endif
#ifdef MIMI_INTEL
        if(m.filter==4) return p.intel.configure(p.device);
#endif
        return -1;
    };
    int result=create();
    // A driver may permit only a single live instance. Reuse the original
    // viewport after releasing both allocations before falling back to TAA.
    if(result && hasSpare()) {
        p.shape[p.current]=m;
        p.close(p.current);
        p.select(1-p.current);
        p.close(p.current);
        result=create();
    }
    p.shape[p.current]=m;
    if(result) {
        p.close(p.current);
        fallback(scene,t,result);
    }
}
bool Vendor::upscale(ID3D12GraphicsCommandList* list,Images image,const Scene& s,Telemetry& t) {
#if !defined(MIMI_NV) && !defined(MIMI_AMD) && !defined(MIMI_INTEL)
    (void)list;(void)image;(void)s;(void)t;
    return false;
#else
    const auto now=SDL_GetTicksNS();
    [[maybe_unused]] const float delta=std::clamp(float(now-impl->previous)*1.e-6f,.5f,250.f);
    impl->previous=now;
    (void)list;(void)image;
    int result=0;
    switch(s.mode.filter) {
        case 1:return false;
#ifdef MIMI_NV
        case 2:result=impl->nv.run(list,image,s);break;
#endif
#ifdef MIMI_AMD
        case 3:result=impl->amd.run(list,image,s,delta);break;
#endif
#ifdef MIMI_INTEL
        case 4:result=impl->intel.run(list,image,s);break;
#endif
        default:return false;
    }
    if(result) {
        if(s.mode.guided) t.caps.reconstruction=false;
        else t.caps.filters[s.mode.filter]=false;
        t.caps.reason=t.notes="重建执行失败 "+std::to_string(result)+"，已回退。";
        t.scaler="时域抗锯齿";
        std::cerr<<"Upscale dispatch failure "<<result<<std::endl;
        return false;
    }
    return true;
#endif
}
}} // namespace gui::gfx
