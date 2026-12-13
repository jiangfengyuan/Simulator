#include "scene.hpp"
#include "vendor.hpp"

#include <windows.h>
#include <d3d12.h>
#include <d3d12sdklayers.h>
#include <dxgi1_6.h>
#include <pix.h>
#include <wrl/client.h>
#include <array>
#include <cstring>
#include <cstdio>
#include <stdexcept>
#include "buildingVS.h"
#include "buildingPS.h"
#include "shadowVS.h"
#include "planeVS.h"
#include "finishPS.h"
#include "resolvePS.h"
#include "hudVS.h"
#include "hudPS.h"
#include "visibilityPS.h"
#include "opaquePS.h"
#include "primaryPS.h"
#include "tracedPS.h"
#include "cameraPS.h"
#include "guidedPS.h"

namespace gui { namespace gfx {
namespace {
using Microsoft::WRL::ComPtr;
struct Marker {
    ID3D12GraphicsCommandList* list;
    Marker(ID3D12GraphicsCommandList* cl,const wchar_t* name):list(cl) {PIXBeginEvent(cl,0,name);}
    ~Marker() {PIXEndEvent(list);}
};
using Resource=ComPtr<ID3D12Resource>;
using Pipeline=ComPtr<ID3D12PipelineState>;
using States=D3D12_RESOURCE_STATES;
constexpr States sampled=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
constexpr States target=D3D12_RESOURCE_STATE_RENDER_TARGET;
constexpr States depthWrite=D3D12_RESOURCE_STATE_DEPTH_WRITE;
constexpr States copyIn=D3D12_RESOURCE_STATE_COPY_DEST;
constexpr States copyOut=D3D12_RESOURCE_STATE_COPY_SOURCE;
constexpr States rays=D3D12_RESOURCE_STATE_RAYTRACING_ACCELERATION_STRUCTURE;
constexpr States show=D3D12_RESOURCE_STATE_PRESENT;
constexpr int frameCount=3;
constexpr UINT stamps=UINT(std::tuple_size<Telemetry::PhaseTimes>::value+1);
constexpr UINT sampleBytes=stamps*sizeof(UINT64);
constexpr DXGI_FORMAT output=DXGI_FORMAT_R8G8B8A8_UNORM;
constexpr DXGI_FORMAT half4=DXGI_FORMAT_R16G16B16A16_FLOAT;
constexpr DXGI_FORMAT half2=DXGI_FORMAT_R16G16_FLOAT;
constexpr DXGI_FORMAT z32=DXGI_FORMAT_D32_FLOAT;

void checked(HRESULT status,const char* context) {
    if(SUCCEEDED(status)) return;
    char code[30];
    std::snprintf(code,sizeof(code)," (0x%08lX)",static_cast<unsigned long>(status));
    throw std::runtime_error(std::string(context)+code);
}
std::string narrow(const wchar_t* s) {
    int n=WideCharToMultiByte(CP_UTF8,0,s,-1,nullptr,0,nullptr,nullptr);
    if(n<2) return {};
    std::string out(n,0);
    WideCharToMultiByte(CP_UTF8,0,s,-1,&out[0],n,nullptr,nullptr);
    out.pop_back();
    return out;
}
std::string processorName() {
    wchar_t name[384]={}; DWORD length=sizeof(name);
    if(RegGetValueW(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
                    L"ProcessorNameString",RRF_RT_REG_SZ,nullptr,name,&length)!=ERROR_SUCCESS) return {};
    auto result=narrow(name);
    const auto begin=result.find_first_not_of(' ');
    return begin==std::string::npos?std::string{}:result.substr(begin);
}

D3D12_HEAP_PROPERTIES heapType(D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES p={};
    p.Type=type;p.CreationNodeMask=1;p.VisibleNodeMask=1;
    return p;
}
Resource buffer(ID3D12Device* gpu,UINT64 bytes,D3D12_HEAP_TYPE memory,States state,
                D3D12_RESOURCE_FLAGS flags=D3D12_RESOURCE_FLAG_NONE) {
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width=std::max<UINT64>(bytes,256);
    desc.Height=desc.MipLevels=desc.DepthOrArraySize=1;
    desc.SampleDesc.Count=1;desc.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;desc.Flags=flags;
    const auto heap=heapType(memory);
    Resource result;
    checked(gpu->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,state,nullptr,
           IID_PPV_ARGS(&result)),"分配 Direct3D 缓冲区");
    return result;
}

void transition(ID3D12GraphicsCommandList* cl,ID3D12Resource* r,States from,States to) {
    if(from==to) return;
    D3D12_RESOURCE_BARRIER b{};
    b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition={r,D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,from,to};
    cl->ResourceBarrier(1,&b);
}
void finishBuild(ID3D12GraphicsCommandList* cl,ID3D12Resource* r) {
    D3D12_RESOURCE_BARRIER b{};
    b.Type=D3D12_RESOURCE_BARRIER_TYPE_UAV;b.UAV.pResource=r;
    cl->ResourceBarrier(1,&b);
}

struct Heap {
    ComPtr<ID3D12DescriptorHeap> heap;
    UINT stride=0;
    void create(ID3D12Device* gpu,D3D12_DESCRIPTOR_HEAP_TYPE t,UINT count) {
        D3D12_DESCRIPTOR_HEAP_DESC desc{};
        desc.NumDescriptors=count;desc.Type=t;
        if(t==D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV) desc.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        checked(gpu->CreateDescriptorHeap(&desc,IID_PPV_ARGS(&heap)),"创建资源视图");
        stride=gpu->GetDescriptorHandleIncrementSize(t);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE at(int slot) const {
        return {heap->GetCPUDescriptorHandleForHeapStart().ptr+slot*stride};
    }
    D3D12_GPU_DESCRIPTOR_HANDLE table() const {return heap->GetGPUDescriptorHandleForHeapStart();}
};

struct Upload {
    Resource memory;
    unsigned char* cpu=nullptr;
    UINT64 capacity=0;
    void reserve(ID3D12Device* gpu,UINT64 bytes) {
        if(capacity>=bytes) return;
        capacity=(bytes+65535u)&~UINT64(65535u);
        memory=buffer(gpu,capacity,D3D12_HEAP_TYPE_UPLOAD,D3D12_RESOURCE_STATE_GENERIC_READ);
        D3D12_RANGE empty{};
        checked(memory->Map(0,&empty,reinterpret_cast<void**>(&cpu)),"映射上传缓冲区");
    }
    void set(ID3D12Device* gpu,const void* data,size_t bytes) {
        if(bytes) {reserve(gpu,bytes);std::memcpy(cpu,data,bytes);}
    }
    auto address() const {return memory->GetGPUVirtualAddress();}
};

struct Flight {
    ComPtr<ID3D12CommandAllocator> allocator;
    Heap descriptors;
    Resource window,sampling;
    std::vector<Resource> retained;
    Upload ui,constants,atlas,instances;
    UINT64 done=0;
    bool timed=false;
};

// Per-scene GPU residency. Static geometry and rigid actors have separate
// BLASes in one aligned allocation. A small TLAS moves the actors each frame.
struct Geometry {
    std::uint64_t key=0;
    Resource vb,ib,blas,tlas,scratch;
    D3D12_VERTEX_BUFFER_VIEW modelVertices{};
    D3D12_INDEX_BUFFER_VIEW modelIndices{};
    std::vector<D3D12_RAYTRACING_INSTANCE_DESC> draws;
    float lastTime=-1;
    UINT64 bytes() const {
        UINT64 total=0;
        for(auto* b:{vb.Get(),ib.Get(),blas.Get(),tlas.Get(),scratch.Get()})
            if(b) total+=b->GetDesc().Width;
        return total;
    }
    void retire(Flight& slot) {
        auto keep=[&](Resource& b){if(b) slot.retained.push_back(std::move(b));};
        keep(vb);keep(ib);keep(blas);keep(tlas);keep(scratch);
    }
};
struct Direct final : Device {
    ComPtr<IDXGIFactory4> factory;
    ComPtr<IDXGIAdapter1> adapter;
    ComPtr<IDXGIAdapter3> monitor;
    ComPtr<ID3D12Device> gpu;
    ComPtr<ID3D12Device5> rt;
    ComPtr<ID3D12InfoQueue> messages;
    void diagnostics();
    Vendor vendor;
    ComPtr<IDXGIFactory4> presentFactory;
    ComPtr<ID3D12Device> presentDevice;
    ComPtr<IDXGISwapChain3> chain;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12GraphicsCommandList4> rayList;
    ComPtr<ID3D12RootSignature> signature;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3D12QueryHeap> timer;
    HANDLE event=nullptr;
    UINT64 submitted=0,ticks=0;
    Flight flight[frameCount];
    int current=0,width=0,height=0;
    bool tearing=false,sync=true,atlasReady=false,begun=false;
    Heap colours,depths;
    Resource clean,overlay,guides[4],visibility;
    struct Surfaces {
        Resource depth,raw,motion,visibility,history[2],guides[4];
        Technique shape;
        void retire(Flight& slot) {
            auto keep=[&](Resource& r){if(r) slot.retained.push_back(std::move(r));};
            keep(depth);keep(raw);keep(motion);keep(visibility);
            for(auto& r:history) keep(r);
            for(auto& r:guides) keep(r);
        }
        bool matches(const Technique& m) const {
            return depth && m.sameSize(shape) && m.guided==shape.guided;
        }
    } spare;
    Technique allocated;
    std::weak_ptr<Comparison> lastProof;
    Resource proof;
    Resource atlas,shadow,depth,raw,motion,history[2];
    Geometry geometry;
    std::deque<Geometry> recent;
    D3D12_INDEX_BUFFER_VIEW guiIndices{};
    D3D12_VERTEX_BUFFER_VIEW guiVertices{};
    Pipeline standard,opaque,visible,primary,tracing,camera,guided,occluders,ui,finalPass,resolve;
    Scene scene;
    Telemetry* meter=nullptr;
    int destination=0;
    ~Direct() override;
    void beforeInput() override {
        if(!begun) {vendor.frameStart();begun=true;}
    }
    void mark(UINT boundary) {
        if(timer) list->EndQuery(timer.Get(),D3D12_QUERY_TYPE_TIMESTAMP,current*stamps+boundary);
    }
    void init(SDL_Window*,Telemetry&);
    void wait(UINT64);
    void drain();
    void resize(int,int);
    void begin(Frame&,Telemetry&);
    void bind();
    void pipelines();
    void sceneTargets();
    void copyAtlas(Board&,Flight&);
    void uploadMesh(Flight&);
    void buildAcceleration(Flight&);
    void describe(Flight&);
    void drawScene(Telemetry&);
    void hud(const Frame&,Flight&,Telemetry&);
    void presentInputs(const Frame&,Telemetry&);
    SDL_Surface* render(Frame&,Telemetry&,bool) override;
    void present() override;
    Resource texture(DXGI_FORMAT,int,int,States,int colour=-1,int z=-1,bool writable=false);
    void view(SDL_Rect);
    void scissor(SDL_Rect);
    void submit();
};

Direct::~Direct() {
    const bool log=SDL_GetHintBoolean("MIMI_GRAPHICS_LOG",false);
    if(log) std::fprintf(stderr,"Exit · flush D3D12\n");
    try {drain();} catch(...) {}
    // Release all application references to proxy swap-chain resources first.
    for(auto& slot:flight) slot.window.Reset();
    spare={};clean.Reset();overlay.Reset();
    if(log) std::fprintf(stderr,"Exit · release presentation context\n");
    vendor.release(true);
    if(log) std::fprintf(stderr,"Exit · release swap chain\n");
    chain.Reset();
    if(log) std::fprintf(stderr,"Exit · release other GPU resources\n");
    if(event) CloseHandle(event);
}
void Direct::wait(UINT64 value) {
    if(value==0 || fence->GetCompletedValue()>=value) return;
    checked(fence->SetEventOnCompletion(value,event),"等待显卡");
    if(WaitForSingleObject(event,15000)!=WAIT_OBJECT_0)
        throw std::runtime_error("显卡未在 15 秒内响应。可用 --compat 重启。");
    checked(gpu->GetDeviceRemovedReason(),"图形设备已失效");
}
void Direct::drain() {
    if(!queue || !event || !fence) return;
    checked(queue->Signal(fence.Get(),++submitted),"同步命令队列");
    wait(submitted);
}
void Direct::init(SDL_Window* window,Telemetry& telemetry) {
    meter=&telemetry;
    auto& caps=telemetry.caps;
    const auto hwnd=static_cast<HWND>(SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                       SDL_PROP_WINDOW_WIN32_HWND_POINTER,nullptr));
    if(!hwnd) throw std::runtime_error("找不到 Windows 窗口");
    if(SDL_GetHintBoolean("MIMI_D3D_DEBUG",false)) {
        ComPtr<ID3D12Debug> debug;
        checked(D3D12GetDebugInterface(IID_PPV_ARGS(&debug)),"D3D12 调试层不可用，请检查 Windows 图形工具");
        debug->EnableDebugLayer();
    }
    checked(CreateDXGIFactory2(0,IID_PPV_ARGS(&factory)),"创建 DXGI");
    ComPtr<IDXGIFactory6> preferred;
    factory.As(&preferred);
    DXGI_ADAPTER_DESC1 gpuDesc{};
    // Only the explicit, isolated --smoke --warp check may request software.
    // Do not silently substitute it for unavailable RT or a failed GPU.
    const bool warp=SDL_GetHintBoolean("MIMI_TEST_WARP",false);
    for(UINT i=0;!warp || i==0;++i) {
        ComPtr<IDXGIAdapter1> candidate;
        HRESULT hr=warp?factory->EnumWarpAdapter(IID_PPV_ARGS(&candidate)):
                   preferred?preferred->EnumAdapterByGpuPreference(i,DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                           IID_PPV_ARGS(&candidate)):factory->EnumAdapters1(i,&candidate);
        if(FAILED(hr)) break;
        if(FAILED(candidate->GetDesc1(&gpuDesc))) continue;
        if(bool(gpuDesc.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)!=warp) continue;
        if(FAILED(D3D12CreateDevice(candidate.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&gpu)))) continue;
        D3D12_FEATURE_DATA_SHADER_MODEL model{D3D_SHADER_MODEL_6_0};
        if(SUCCEEDED(gpu->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&model,sizeof(model))) &&
           model.HighestShaderModel>=D3D_SHADER_MODEL_6_0) {adapter=candidate;break;}
        gpu.Reset();
    }
    if(!adapter) throw std::runtime_error(warp?"无法创建支持 Shader Model 6.0 的 WARP 测试设备":
                                             "未找到支持 Shader Model 6.0 的显卡");
    if(SDL_GetHintBoolean("MIMI_D3D_DEBUG",false)) {
        checked(gpu.As(&messages),"取得 D3D12 调试消息");
        std::fprintf(stderr,"MimiEnterprise / D3D12 debug layer enabled\n");
    }
    caps.api=warp?"Direct3D 12 WARP":"Direct3D 12";caps.gpu=narrow(gpuDesc.Description);caps.cpu=processorName();
    caps.dedicatedMiB=caps.memoryMiB=float(gpuDesc.DedicatedVideoMemory)/1048576;
#if defined(_M_ARM64) || defined(__aarch64__)
    caps.armNvidia=gpuDesc.VendorId==0x10de;
#endif
    LARGE_INTEGER version{};
    if(SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice),&version))) {
        caps.driver=std::to_string(HIWORD(version.HighPart))+"."+std::to_string(LOWORD(version.HighPart))+
                    "."+std::to_string(HIWORD(version.LowPart))+"."+std::to_string(LOWORD(version.LowPart));
    }
    adapter.As(&monitor);
    D3D12_FEATURE_DATA_ARCHITECTURE1 arch{};
    if(SUCCEEDED(gpu->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE1,&arch,sizeof(arch))))
        caps.uma=arch.UMA!=0;
    else {
        D3D12_FEATURE_DATA_ARCHITECTURE legacy{};
        if(SUCCEEDED(gpu->CheckFeatureSupport(D3D12_FEATURE_ARCHITECTURE,&legacy,sizeof(legacy))))
            caps.uma=legacy.UMA!=0;
    }
    // RTX Spark reports a dedicated carveout. DXGI's local budget includes
    // the shared segment as well. Do not sum these or assume the carveout
    // represents the total memory available for a scene.
    DXGI_QUERY_VIDEO_MEMORY_INFO local{};
    if(monitor && SUCCEEDED(monitor->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&local)) &&
       local.Budget) {
        caps.memoryMiB=local.Budget/1048576.f;
        caps.usedMiB=local.CurrentUsage/1048576.f;
    }
    D3D12_FEATURE_DATA_D3D12_OPTIONS5 options{};
    D3D12_FEATURE_DATA_SHADER_MODEL sm{D3D_SHADER_MODEL_6_5};
    // Testing can suppress optional features, never assert support for
    // something the selected device or operating system does not expose.
    caps.ray=!warp && !SDL_GetHintBoolean("MIMI_DISABLE_RAYS",false) &&
             SUCCEEDED(gpu->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5,&options,sizeof(options))) &&
             options.RaytracingTier>=D3D12_RAYTRACING_TIER_1_1 &&
             SUCCEEDED(gpu->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL,&sm,sizeof(sm))) &&
             sm.HighestShaderModel>=D3D_SHADER_MODEL_6_5 && SUCCEEDED(gpu.As(&rt));
    ComPtr<IDXGIFactory5> flags;
    BOOL support=false;
    if(SUCCEEDED(factory.As(&flags)) && SUCCEEDED(flags->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING,
          &support,sizeof(support)))) tearing=support!=0;
    if(!warp) vendor.attach(gpu.Get(),gpuDesc,telemetry);
    presentFactory=factory;presentDevice=gpu;
    auto* dxgi=presentFactory.Detach();
    auto* d3d=presentDevice.Detach();
    vendor.attachPresentation(dxgi,d3d);
    presentFactory.Attach(dxgi);presentDevice.Attach(d3d);
    D3D12_COMMAND_QUEUE_DESC q{};
    checked(presentDevice->CreateCommandQueue(&q,IID_PPV_ARGS(&queue)),"创建 Direct3D 命令队列");
    checked(gpu->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),"创建帧同步对象");
    event=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    if(!event) throw std::runtime_error("无法创建 GPU 完成事件");
    colours.create(gpu.Get(),D3D12_DESCRIPTOR_HEAP_TYPE_RTV,frameCount+11);
    depths.create(gpu.Get(),D3D12_DESCRIPTOR_HEAP_TYPE_DSV,2);
    D3D12_QUERY_HEAP_DESC query{D3D12_QUERY_HEAP_TYPE_TIMESTAMP,frameCount*stamps,0};
    if(SUCCEEDED(queue->GetTimestampFrequency(&ticks)))
        gpu->CreateQueryHeap(&query,IID_PPV_ARGS(&timer));
    for(auto& slot:flight) {
        checked(gpu->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&slot.allocator)),
               "创建每帧分配器");
        slot.descriptors.create(gpu.Get(),D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,12);
        if(timer) slot.sampling=buffer(gpu.Get(),sampleBytes,D3D12_HEAP_TYPE_READBACK,copyIn);
    }
    checked(gpu->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,flight[0].allocator.Get(),nullptr,
                                   IID_PPV_ARGS(&list)),"创建绘制命令");
    checked(list->Close(),"初始化命令");
    if(caps.ray && FAILED(list.As(&rayList))) {rt.Reset();caps.ray=false;}
    pipelines();
    caps.reconstruction=caps.reconstruction && bool(guided);
    atlas=texture(DXGI_FORMAT_R8_UNORM,Board::width,Board::height,copyIn);
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.BufferCount=frameCount;desc.Format=output;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;desc.SampleDesc.Count=1;
    desc.Flags=tearing?DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING:0;
    RECT client{};
    if(GetClientRect(hwnd,&client)) {
        desc.Width=UINT(client.right-client.left);desc.Height=UINT(client.bottom-client.top);
    }
    chain.Attach(vendor.swapchain(queue.Get(),factory.Get(),hwnd,desc,telemetry));
    if(!chain) {
        ComPtr<IDXGISwapChain1> swap;
        checked(presentFactory->CreateSwapChainForHwnd(queue.Get(),hwnd,&desc,nullptr,nullptr,&swap),"创建 Direct3D 交换链");
        checked(swap.As(&chain),"查询 DXGI 交换链");
    }
    factory->MakeWindowAssociation(hwnd,DXGI_MWA_NO_ALT_ENTER);
}

void Direct::pipelines() {
    D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV,12,0,0,0};
    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[0].Descriptor.ShaderRegister=0;
    params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable={1,&range};
    params[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
    D3D12_STATIC_SAMPLER_DESC samplers[3]{};
    for(int i=0;i<3;++i) {
        auto& s=samplers[i];
        s.Filter=i==0?D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT:
                 i==1?D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT:D3D12_FILTER_MIN_MAG_MIP_POINT;
        s.AddressU=s.AddressV=s.AddressW=D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        s.ComparisonFunc=i==1?D3D12_COMPARISON_FUNC_LESS_EQUAL:D3D12_COMPARISON_FUNC_ALWAYS;
        s.MaxLOD=D3D12_FLOAT32_MAX;
        s.MaxAnisotropy=1;s.ShaderRegister=i;s.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
    }
    D3D12_ROOT_SIGNATURE_DESC desc{2,params,3,samplers,D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
    ComPtr<ID3DBlob> blob,msg;
    checked(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&msg),"编译 Direct3D 根签名");
    checked(gpu->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&signature)),
            "加载 Direct3D 根签名");
    D3D12_INPUT_ELEMENT_DESC text[]={
        {"POSITION",0,DXGI_FORMAT_R32G32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,8,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,24,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}};
    static_assert(sizeof(SDL_Vertex)==32,"SDL geometry layout");
    D3D12_INPUT_ELEMENT_DESC models[]={
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,12,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"COLOR",0,DXGI_FORMAT_R32_UINT,0,24,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32_UINT,0,28,D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,0}};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso{};
    pso.pRootSignature=signature.Get();
    pso.SampleMask=UINT_MAX;pso.SampleDesc.Count=1;
    pso.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;pso.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;
    pso.RasterizerState.DepthClipEnable=TRUE;
    auto& blend=pso.BlendState.RenderTarget[0];
    blend.RenderTargetWriteMask=D3D12_COLOR_WRITE_ENABLE_ALL;
    blend.SrcBlend=D3D12_BLEND_SRC_ALPHA;blend.DestBlend=D3D12_BLEND_INV_SRC_ALPHA;
    blend.BlendOp=blend.BlendOpAlpha=D3D12_BLEND_OP_ADD;
    blend.SrcBlendAlpha=D3D12_BLEND_ONE;blend.DestBlendAlpha=D3D12_BLEND_INV_SRC_ALPHA;
    blend.BlendEnable=TRUE;
    pso.InputLayout={text,3};
    pso.VS={hudVS,sizeof(hudVS)};pso.PS={hudPS,sizeof(hudPS)};
    pso.NumRenderTargets=1;pso.RTVFormats[0]=output;
    checked(gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&ui)),"编译管理簿绘制管线");
    blend.BlendEnable=FALSE;
    pso.InputLayout={nullptr,0};
    pso.VS={planeVS,sizeof(planeVS)};pso.PS={finishPS,sizeof(finishPS)};
    checked(gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&finalPass)),"编译显示管线");
    pso.PS={resolvePS,sizeof(resolvePS)};pso.RTVFormats[0]=half4;
    checked(gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&resolve)),"编译时域抗锯齿");
    pso.InputLayout={models,4};
    pso.DepthStencilState.DepthEnable=TRUE;
    pso.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ALL;
    pso.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_LESS_EQUAL;
    pso.DSVFormat=z32;
    pso.NumRenderTargets=2;pso.RTVFormats[1]=half2;
    pso.VS={buildingVS,sizeof(buildingVS)};pso.PS={buildingPS,sizeof(buildingPS)};
    checked(gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&standard)),"编译立体沙盘光栅管线");
    const auto raster=pso;
    // The opaque-only shader needs only SM 6.0, so a non-DXR adapter
    // also skips hidden pixel shading. Keep the forward path for low VRAM.
    pso.NumRenderTargets=1;
    pso.RTVFormats[0]=DXGI_FORMAT_R32G32_UINT;
    pso.RTVFormats[1]=DXGI_FORMAT_UNKNOWN;
    pso.PS={visibilityPS,sizeof(visibilityPS)};
    if(FAILED(gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&visible)))) rt.Reset();
    if(visible) {
        pso.InputLayout={nullptr,0};
        pso.VS={planeVS,sizeof(planeVS)};
        if(rt) {
            pso.PS={primaryPS,sizeof(primaryPS)};
            gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&primary));
        }
        pso=raster;
        pso.InputLayout={nullptr,0};
        pso.DepthStencilState.DepthEnable=FALSE;
        pso.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ZERO;
        pso.DSVFormat=DXGI_FORMAT_UNKNOWN;
        pso.VS={planeVS,sizeof(planeVS)};
        pso.PS={opaquePS,sizeof(opaquePS)};
        if(!SDL_GetHintBoolean("MIMI_FORWARD_RASTER",false))
            gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&opaque));
        if(rt) {
            pso.PS={tracedPS,sizeof(tracedPS)};
            if(FAILED(gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&tracing)))) rt.Reset();
        }
    }
    if(tracing) {
        if(primary) {
            pso.PS={cameraPS,sizeof(cameraPS)};
            if(FAILED(gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&camera)))) primary.Reset();
        }
        pso.NumRenderTargets=6;
        pso.RTVFormats[2]=pso.RTVFormats[3]=pso.RTVFormats[4]=half4;
        pso.RTVFormats[5]=DXGI_FORMAT_R16_FLOAT;
        pso.PS={guidedPS,sizeof(guidedPS)};
        gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&guided));
    }
    pso=raster;
    pso.NumRenderTargets=0;
    for(auto& fmt:pso.RTVFormats) fmt=DXGI_FORMAT_UNKNOWN;
    pso.PS={};pso.VS={shadowVS,sizeof(shadowVS)};
    pso.RasterizerState.DepthBias=2;pso.RasterizerState.SlopeScaledDepthBias=1.24f;
    checked(gpu->CreateGraphicsPipelineState(&pso,IID_PPV_ARGS(&occluders)),"编译光源深度管线");
}

Resource Direct::texture(DXGI_FORMAT format,int w,int h,States state,int colour,int z,bool writable) {
    const auto heap=heapType(D3D12_HEAP_TYPE_DEFAULT);
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;desc.Width=w;desc.Height=h;
    desc.DepthOrArraySize=desc.MipLevels=1;desc.Format=z<0?format:DXGI_FORMAT_R32_TYPELESS;
    desc.SampleDesc.Count=1;
    if(z>=0) desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    if(colour>=0) desc.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if(writable) desc.Flags|=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    D3D12_CLEAR_VALUE clear{};
    clear.Format=format;
    if(z>=0) clear.DepthStencil.Depth=1;
    Resource result;
    checked(gpu->CreateCommittedResource(&heap,D3D12_HEAP_FLAG_NONE,&desc,state,(z>=0 || colour>=0)?&clear:nullptr,
                                         IID_PPV_ARGS(&result)),"分配图形纹理");
    if(colour>=0) gpu->CreateRenderTargetView(result.Get(),nullptr,colours.at(colour));
    if(z>=0) {
        D3D12_DEPTH_STENCIL_VIEW_DESC dsv{};
        dsv.Format=z32;dsv.ViewDimension=D3D12_DSV_DIMENSION_TEXTURE2D;
        gpu->CreateDepthStencilView(result.Get(),&dsv,depths.at(z));
    }
    return result;
}
void Direct::resize(int w,int h) {
    if(w==width && h==height) return;
    drain();
    vendor.release(false);
    for(auto& slot:flight) slot.window.Reset();
    spare={};clean.Reset();overlay.Reset();
    checked(chain->ResizeBuffers(frameCount,w,h,output,tearing?DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING:0),
            "调整 Direct3D 输出尺寸");
    width=w;height=h;
    for(int i=0;i<frameCount;++i) {
        checked(chain->GetBuffer(i,IID_PPV_ARGS(&flight[i].window)),"取得交换链图像");
        gpu->CreateRenderTargetView(flight[i].window.Get(),nullptr,colours.at(i));
    }
    scene.invalidate();
}
void Direct::sceneTargets() {
    const auto& m=scene.mode;
    auto& slot=flight[current];
    const bool reshape=!depth || !allocated.sameSize(m) || allocated.guided!=m.guided;
    const bool configure=reshape || allocated.filter!=m.filter || allocated.upscale!=m.upscale;
    const auto& caps=meter->caps;
    const bool cache=canKeepSurfaces(caps,allocated,m);
    const bool pair=configure && canKeepReconstruction(caps,allocated,m);
    const bool resumed=pair && vendor.resume(m);
    if(configure && (clean || (!resumed && (m.filter!=1 || allocated.filter!=1)))) {
        // Recreating a context or replacing tagged frame-generation buffers
        // requires idle resources. A cached resolve only switches handles.
        drain();vendor.release(false);
    }
    auto keep=[&](Resource& r){if(r) slot.retained.push_back(std::move(r));};
    if(!shadow || int(shadow->GetDesc().Width)!=m.shadow) {
        keep(shadow);shadow=texture(z32,m.shadow,m.shadow,sampled,-1,0);
    }
    if(reshape) {
        // The open book and the desk have two common viewport sizes. Reuse
        // both without reusing their temporal histories after a camera cut.
        Surfaces next;
        if(cache && spare.matches(m)) next=std::move(spare);
        else spare.retire(slot);
        if(cache) {
            spare.shape=allocated;spare.depth=std::move(depth);spare.raw=std::move(raw);
            spare.motion=std::move(motion);spare.visibility=std::move(visibility);
            for(int i=0;i<2;++i) spare.history[i]=std::move(history[i]);
            for(int i=0;i<4;++i) spare.guides[i]=std::move(guides[i]);
        } else {
            keep(depth);keep(raw);keep(motion);keep(visibility);
            for(auto& r:history) keep(r);
            for(auto& r:guides) keep(r);
        }
        if(next.depth) {
            depth=std::move(next.depth);raw=std::move(next.raw);
            motion=std::move(next.motion);visibility=std::move(next.visibility);
            D3D12_DEPTH_STENCIL_VIEW_DESC dsv{};
            dsv.Format=z32;dsv.ViewDimension=D3D12_DSV_DIMENSION_TEXTURE2D;
            gpu->CreateDepthStencilView(depth.Get(),&dsv,depths.at(1));
            auto set=[&](Resource& r,int offset) {
                if(r) gpu->CreateRenderTargetView(r.Get(),nullptr,colours.at(frameCount+offset));
            };
            set(raw,0);set(motion,1);set(visibility,10);
            for(int i=0;i<2;++i) {history[i]=std::move(next.history[i]);set(history[i],2+i);}
            for(int i=0;i<4;++i) {guides[i]=std::move(next.guides[i]);set(guides[i],6+i);}
        } else {
            depth=texture(z32,m.width,m.height,sampled,-1,1);
            raw=texture(half4,m.width,m.height,sampled,frameCount);
            motion=texture(half2,m.width,m.height,sampled,frameCount+1);
            for(int i=0;i<2;++i) history[i]=texture(half4,m.outW,m.outH,sampled,frameCount+2+i,-1,true);
            if(m.guided) for(int i=0;i<4;++i)
                guides[i]=texture(i==3?DXGI_FORMAT_R16_FLOAT:half4,m.width,m.height,sampled,frameCount+6+i);
        }
        clean.Reset();overlay.Reset();
        destination=0;
    }
    // Avoid a new 8-byte visibility attachment on a constrained device.
    const float extraMiB=float(UINT64(m.width)*m.height*8)/(1024*1024);
    const bool budget=caps.memoryMiB>=3000 && caps.usedMiB+extraMiB<caps.memoryMiB*.82f;
    if(m.light<2 && (!opaque || !budget)) keep(visibility);
    if((m.light>=2 || (opaque && budget)) && !visibility)
        visibility=texture(DXGI_FORMAT_R32G32_UINT,m.width,m.height,sampled,frameCount+10);
    allocated=m;
    if(configure && !resumed) vendor.configure(scene,*meter,pair);
}
void Direct::begin(Frame& f,Telemetry& t) {
    resize(f.outW,f.outH);
    current=int(chain->GetCurrentBackBufferIndex());
    auto& slot=flight[current];
    wait(slot.done);slot.retained.clear();
    t.phaseTimesValid=false;
    if(slot.timed && ticks) {
        D3D12_RANGE region{0,sampleBytes};
        UINT64* times=nullptr;
        if(SUCCEEDED(slot.sampling->Map(0,&region,reinterpret_cast<void**>(&times)))) {
            // The fence for this back buffer is already complete. Never insert
            // a blocking wait just to update the CPU-readable performance graph.
            if(std::is_sorted(times,times+stamps)) {
                const double ms=1000./double(ticks);
                t.gpuTime=float((times[stamps-1]-times[0])*ms);
                for(UINT i=0;i+1<stamps;++i) t.phases[i]=float((times[i+1]-times[i])*ms);
                t.phaseTimesValid=true;
            }
            D3D12_RANGE empty{};
            slot.sampling->Unmap(0,&empty);
        }
    }
    if(monitor) {
        DXGI_QUERY_VIDEO_MEMORY_INFO mem{};
        if(SUCCEEDED(monitor->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&mem)) && mem.Budget) {
            t.caps.usedMiB=mem.CurrentUsage/1048576.f;t.caps.memoryMiB=mem.Budget/1048576.f;
        }
    }
    if(!geometryAllowance(t.caps)) {
        // Everything in these caches was queued before this slot. Keep the
        // resources alive through its fence, even without a scene change.
        for(auto& g:recent) g.retire(slot);
        recent.clear();
        spare.retire(slot);
        if(vendor.hasSpare()) {drain();vendor.discardSpare();}
    }
    beforeInput(); // Offscreen captures and validation have no event loop.
    begun=false;
    scene.plan(f,t);
    vendor.plan(scene,t);
    scene.prepare(f,t);
    if(scene.active && (scene.reallocate || !depth)) {
        sceneTargets();
        scene.report(f,t);
    }
    vendor.submission();
    checked(slot.allocator->Reset(),"重置显卡分配器");
    checked(list->Reset(slot.allocator.Get(),nullptr),"重置绘制命令");
    sync=f.options.vsync!=0;
    mark(0);
}
void Direct::copyAtlas(Board& board,Flight& slot) {
    if(board.dirtyEnd<=board.dirtyBegin) return;
    int heightRows=board.dirtyEnd-board.dirtyBegin;
    slot.atlas.set(gpu.Get(),board.pixels.data()+Board::width*board.dirtyBegin,Board::width*heightRows);
    if(atlasReady) transition(list.Get(),atlas.Get(),sampled,copyIn);
    D3D12_TEXTURE_COPY_LOCATION dst{},src{};
    dst.pResource=atlas.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    src.pResource=slot.atlas.memory.Get();src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    src.PlacedFootprint.Footprint={DXGI_FORMAT_R8_UNORM,Board::width,UINT(heightRows),1,Board::width};
    list->CopyTextureRegion(&dst,0,board.dirtyBegin,0,&src,nullptr);
    transition(list.Get(),atlas.Get(),copyIn,sampled);
    atlasReady=true;board.dirtyBegin=Board::height;board.dirtyEnd=0;
}

void Direct::uploadMesh(Flight& slot) {
    Marker marker(list.Get(),L"MimiEnterprise / Geometry upload");
    auto& mesh=scene.mesh;
    const UINT vs=UINT(mesh.vertices.size()*sizeof(Vertex)),is=UINT(mesh.indices.size()*sizeof(uint));
    auto hit=std::find_if(recent.begin(),recent.end(),[&](const Geometry& g){return g.key==mesh.key;});
    Geometry next;
    if(hit!=recent.end()) {next=std::move(*hit);recent.erase(hit);}
    if(geometry.key) recent.push_front(std::move(geometry));
    geometry=std::move(next);
    const auto& caps=meter->caps;
    const auto budget=geometryAllowance(caps);
    UINT64 total=0;
    for(const auto& entry:recent) total+=entry.bytes();
    while(total>budget || recent.size()>7) {
        total-=recent.back().bytes();
        recent.back().retire(slot);recent.pop_back();
    }
    if(geometry.vb) return;
    geometry.key=mesh.key;
    auto& vb=geometry.vb;auto& ib=geometry.ib;
    Upload staging;
    staging.reserve(gpu.Get(),vs+is);
    std::memcpy(staging.cpu,mesh.vertices.data(),vs);
    std::memcpy(staging.cpu+vs,mesh.indices.data(),is);
    vb=buffer(gpu.Get(),vs,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
    ib=buffer(gpu.Get(),is,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
    list->CopyBufferRegion(vb.Get(),0,staging.memory.Get(),0,vs);
    list->CopyBufferRegion(ib.Get(),0,staging.memory.Get(),vs,is);
    const auto read=sampled|D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    transition(list.Get(),vb.Get(),copyIn,read|D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
    transition(list.Get(),ib.Get(),copyIn,read|D3D12_RESOURCE_STATE_INDEX_BUFFER);
    geometry.modelVertices={vb->GetGPUVirtualAddress(),vs,sizeof(Vertex)};
    geometry.modelIndices={ib->GetGPUVirtualAddress(),is,DXGI_FORMAT_R32_UINT};
    slot.retained.push_back(staging.memory);
}
void Direct::buildAcceleration(Flight& slot) {
    const auto& mesh=scene.mesh;
    const auto now=scene.u.world.x;
    auto& g=geometry;
    const bool buildMeshes=!g.blas;
    if(!buildMeshes && (mesh.moving.empty() || g.lastTime==now)) return;
    Marker marker(list.Get(),buildMeshes?L"MimiEnterprise / DXR geometry build":L"MimiEnterprise / Actor transforms");
    constexpr auto uav=D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS top{};
    top.Type=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL;
    top.Flags=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE |
              D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_ALLOW_UPDATE;
    top.DescsLayout=D3D12_ELEMENTS_LAYOUT_ARRAY;
    top.NumDescs=UINT(mesh.moving.size())+1;
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC build{};
    if(buildMeshes) {
        auto align=[](UINT64 n){return (n+255ull)&~255ull;};
        D3D12_RAYTRACING_GEOMETRY_DESC triangles{};
        triangles.Type=D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;
        triangles.Flags=D3D12_RAYTRACING_GEOMETRY_FLAG_OPAQUE;
        auto& geo=triangles.Triangles;
        geo.IndexFormat=DXGI_FORMAT_R32_UINT;
        geo.VertexFormat=DXGI_FORMAT_R32G32B32_FLOAT;
        geo.VertexCount=UINT(mesh.vertices.size());
        geo.VertexBuffer={g.modelVertices.BufferLocation,sizeof(Vertex)};
        D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS bottom{};
        bottom.Type=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL;
        bottom.Flags=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE;
        bottom.DescsLayout=D3D12_ELEMENTS_LAYOUT_ARRAY;bottom.NumDescs=1;
        bottom.pGeometryDescs=&triangles;
        auto setRange=[&](UINT i) {
            UINT first=i?mesh.moving[i-1].first:0;
            geo.IndexBuffer=g.modelIndices.BufferLocation+UINT64(first)*sizeof(uint);
            geo.IndexCount=i?mesh.moving[i-1].count:mesh.staticIndices;
            return first/3;
        };
        std::vector<UINT64> offsets(top.NumDescs),temporaries(top.NumDescs);
        UINT64 size=0,work=0;
        for(UINT i=0;i<top.NumDescs;++i) {
            setRange(i);
            D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO n{};
            rt->GetRaytracingAccelerationStructurePrebuildInfo(&bottom,&n);
            offsets[i]=size;temporaries[i]=work;
            size+=align(n.ResultDataMaxSizeInBytes);
            work+=align(n.ScratchDataSizeInBytes);
        }
        auto scratch=buffer(gpu.Get(),work,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,uav);
        g.blas=buffer(gpu.Get(),size,D3D12_HEAP_TYPE_DEFAULT,rays,uav);
        g.draws.resize(top.NumDescs);
        for(UINT i=0;i<top.NumDescs;++i) {
            auto& inst=g.draws[i];
            inst={};
            for(int k=0;k<3;++k) inst.Transform[k][k]=1;
            inst.InstanceID=setRange(i);inst.InstanceMask=255;
            inst.AccelerationStructure=g.blas->GetGPUVirtualAddress()+offsets[i];
            build.Inputs=bottom;
            build.DestAccelerationStructureData=inst.AccelerationStructure;
            build.ScratchAccelerationStructureData=scratch->GetGPUVirtualAddress()+temporaries[i];
            rayList->BuildRaytracingAccelerationStructure(&build,0,nullptr);
        }
        finishBuild(list.Get(),g.blas.Get());
        slot.retained.push_back(scratch);
        D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO n{};
        rt->GetRaytracingAccelerationStructurePrebuildInfo(&top,&n);
        g.tlas=buffer(gpu.Get(),n.ResultDataMaxSizeInBytes,D3D12_HEAP_TYPE_DEFAULT,rays,uav);
        g.scratch=buffer(gpu.Get(),std::max(n.UpdateScratchDataSizeInBytes,n.ScratchDataSizeInBytes),
                         D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON,uav);
    } else {
        // Serialize the in-place refit behind all prior TraceRayInline reads.
        finishBuild(list.Get(),g.tlas.Get());
        top.Flags|=D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PERFORM_UPDATE;
        build.SourceAccelerationStructureData=g.tlas->GetGPUVirtualAddress();
    }
    for(std::size_t i=0;i<mesh.moving.size();++i) {
        const auto p=motionOffset(mesh.moving[i].tag,now);
        auto& m=g.draws[i+1].Transform;
        m[0][3]=p.x;m[1][3]=p.y;m[2][3]=p.z;
    }
    slot.instances.set(gpu.Get(),g.draws.data(),g.draws.size()*sizeof(g.draws[0]));
    top.InstanceDescs=slot.instances.address();
    build.Inputs=top;
    build.ScratchAccelerationStructureData=g.scratch->GetGPUVirtualAddress();
    build.DestAccelerationStructureData=g.tlas->GetGPUVirtualAddress();
    rayList->BuildRaytracingAccelerationStructure(&build,0,nullptr);
    finishBuild(list.Get(),g.tlas.Get());
    g.lastTime=now;
}
void Direct::describe(Flight& slot) {
    auto& heap=slot.descriptors;
    auto srv=[&](int i,Resource& r,DXGI_FORMAT format) {
        D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
        desc.Format=format;desc.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        desc.ViewDimension=D3D12_SRV_DIMENSION_TEXTURE2D;desc.Texture2D.MipLevels=1;
        gpu->CreateShaderResourceView(r.Get(),&desc,heap.at(i));
    };
    srv(0,atlas,DXGI_FORMAT_R8_UNORM);
    srv(10,proof,DXGI_FORMAT_R8G8B8A8_UNORM);
    srv(11,visibility,DXGI_FORMAT_R32G32_UINT);
    srv(1,shadow,DXGI_FORMAT_R32_FLOAT);srv(2,raw,half4);
    srv(3,depth,DXGI_FORMAT_R32_FLOAT);srv(4,motion,half2);
    srv(5,history[destination^1],half4);srv(6,history[destination],half4);
    D3D12_SHADER_RESOURCE_VIEW_DESC desc{};
    desc.Shader4ComponentMapping=D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    if(geometry.tlas) {
        desc.ViewDimension=D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE;
        desc.RaytracingAccelerationStructure.Location=geometry.tlas->GetGPUVirtualAddress();
        gpu->CreateShaderResourceView(nullptr,&desc,heap.at(7));
    } else {
        Resource empty;
        srv(7,empty,DXGI_FORMAT_R8_UNORM);
    }
    int index=8;
    for(ID3D12Resource* r:{geometry.vb.Get(),geometry.ib.Get()}) {
        desc.ViewDimension=D3D12_SRV_DIMENSION_BUFFER;
        desc.Format=DXGI_FORMAT_R32_TYPELESS;
        desc.Buffer={0,r?UINT(r->GetDesc().Width/4):1u,0,D3D12_BUFFER_SRV_FLAG_RAW};
        gpu->CreateShaderResourceView(r,&desc,heap.at(index++));
    }
    slot.constants.set(gpu.Get(),&scene.u,sizeof(scene.u));
}
void Direct::scissor(SDL_Rect rect) {
    D3D12_RECT r={rect.x,rect.y,rect.x+rect.w,rect.y+rect.h};
    list->RSSetScissorRects(1,&r);
}
void Direct::view(SDL_Rect rect) {
    D3D12_VIEWPORT vp={float(rect.x),float(rect.y),float(rect.w),float(rect.h),0,1};
    list->RSSetViewports(1,&vp);scissor(rect);
}
void Direct::bind() {
    auto& slot=flight[current];
    ID3D12DescriptorHeap* heap=slot.descriptors.heap.Get();
    list->SetDescriptorHeaps(1,&heap);
    list->SetGraphicsRootSignature(signature.Get());
    list->SetGraphicsRootConstantBufferView(0,slot.constants.address());
    list->SetGraphicsRootDescriptorTable(1,slot.descriptors.table());
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
}
void Direct::drawScene(Telemetry& telemetry) {
    const auto& m=scene.mode;
    auto* cl=list.Get();
    const UINT count=UINT(scene.mesh.indices.size());
    cl->IASetVertexBuffers(0,1,&geometry.modelVertices);cl->IASetIndexBuffer(&geometry.modelIndices);
    // A traced key light needs no simultaneous shadow map. At night no
    // direct sunlight reaches the model, independent of the chosen mode.
    if(scene.updateShadow()) {
        Marker pass(cl,L"MimiEnterprise / Solar shadow map");
        transition(cl,shadow.Get(),sampled,depthWrite);
        view({0,0,m.shadow,m.shadow});
        auto shadowDepth=depths.at(0);
        cl->OMSetRenderTargets(0,nullptr,FALSE,&shadowDepth);
        cl->ClearDepthStencilView(shadowDepth,D3D12_CLEAR_FLAG_DEPTH,1,0,0,nullptr);
        cl->SetPipelineState(occluders.Get());
        cl->DrawIndexedInstanced(count,1,0,0,0);
        transition(cl,shadow.Get(),depthWrite,sampled);
        ++telemetry.draws;
    }
    mark(2);
    PIXBeginEvent(cl,0,m.light>=3?L"MimiEnterprise / Path tracing":m.light==2?
        L"MimiEnterprise / Inline ray queries":L"MimiEnterprise / PBR raster");
    transition(cl,depth.Get(),sampled,depthWrite);
    transition(cl,raw.Get(),sampled,target);
    transition(cl,motion.Get(),sampled,target);
    view({0,0,m.width,m.height});
    auto dsv=depths.at(1);
    auto rtvs=colours.at(frameCount);
    const float zero[4]={0,0,0,0};
    cl->ClearDepthStencilView(dsv,D3D12_CLEAR_FLAG_DEPTH,1,0,0,nullptr);
    if(m.light>=2 || (opaque && visibility)) {
        {
            Marker pass(cl,L"MimiEnterprise / Primary visibility");
            transition(cl,visibility.Get(),sampled,target);
            const auto id=colours.at(frameCount+10);
            cl->OMSetRenderTargets(1,&id,FALSE,&dsv);
            cl->ClearRenderTargetView(id,zero,0,nullptr);
            if(scene.resolved.fullPath) {
                Marker raysPass(cl,L"MimiEnterprise / Camera rays");
                cl->SetPipelineState(primary.Get());
                cl->DrawInstanced(3,1,0,0);
            } else {
                cl->SetPipelineState(visible.Get());
                cl->DrawIndexedInstanced(count,1,0,0,0);
            }
            transition(cl,visibility.Get(),target,sampled);
            transition(cl,depth.Get(),depthWrite,sampled);
            ++telemetry.draws;
        }
        Marker pass(cl,L"MimiEnterprise / Visible surface lighting");
        if(m.guided) {
            D3D12_CPU_DESCRIPTOR_HANDLE outputs[]={rtvs,colours.at(frameCount+1),colours.at(frameCount+6),
                colours.at(frameCount+7),colours.at(frameCount+8),colours.at(frameCount+9)};
            for(auto& guide:guides) transition(cl,guide.Get(),sampled,target);
            cl->OMSetRenderTargets(6,outputs,FALSE,nullptr);
        } else cl->OMSetRenderTargets(2,&rtvs,TRUE,nullptr);
        cl->SetPipelineState(m.light<2?opaque.Get():m.guided?guided.Get():
                             scene.resolved.fullPath?camera.Get():tracing.Get());
        cl->DrawInstanced(3,1,0,0);
    } else {
        cl->OMSetRenderTargets(2,&rtvs,TRUE,&dsv);
        cl->ClearRenderTargetView(colours.at(frameCount+1),zero,0,nullptr);
        cl->ClearRenderTargetView(rtvs,zero,0,nullptr);
        cl->SetPipelineState(standard.Get());
        cl->DrawIndexedInstanced(count,1,0,0,0);
        transition(cl,depth.Get(),depthWrite,sampled);
    }
    transition(cl,raw.Get(),target,sampled);
    transition(cl,motion.Get(),target,sampled);
    ++telemetry.draws;
    PIXEndEvent(cl);
    mark(3);
    Marker marker(cl,L"MimiEnterprise / Temporal reconstruction");
    auto* image=history[destination].Get();
    if(m.filter>=2) {
        const auto compute=D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
        const auto writable=D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
        for(auto* src:{raw.Get(),depth.Get(),motion.Get()}) transition(cl,src,sampled,compute);
        transition(cl,image,sampled,writable);
        Images inputs{raw.Get(),depth.Get(),motion.Get(),image};
        if(m.guided) for(int k=0;k<4;++k) {
            inputs.guides[k]=guides[k].Get();transition(cl,inputs.guides[k],target,compute);
        }
        const bool rebuilt=vendor.upscale(cl,inputs,scene,telemetry);
        // A provider may leave compute root descriptors pointing at its
        // own mutable intermediates. Restore both pipelines before the HUD.
        cl->ClearState(nullptr);
        if(m.guided) for(auto* g:inputs.guides) transition(cl,g,compute,sampled);
        for(auto* src:{raw.Get(),depth.Get(),motion.Get()}) transition(cl,src,compute,sampled);
        transition(cl,image,writable,sampled);
        bind();
        if(rebuilt) return;
        scene.invalidate();
    }
    transition(cl,image,sampled,target);
    view({0,0,m.outW,m.outH});
    auto historyRtv=colours.at(frameCount+2+destination);
    cl->OMSetRenderTargets(1,&historyRtv,FALSE,nullptr);
    cl->SetPipelineState(resolve.Get());
    cl->DrawInstanced(3,1,0,0);
    transition(cl,image,target,sampled);
    ++telemetry.draws;
}

void Direct::hud(const Frame& f,Flight& slot,Telemetry& stats) {
    auto* cl=list.Get();
    Marker marker(cl,L"MimiEnterprise / Composition and ledger");
    const UINT vs=UINT(f.vertices.size()*sizeof(SDL_Vertex));
    const UINT is=UINT(f.indices.size()*sizeof(int));
    // Proxy swap chains provide ordinary textures whose optimized clear
    // value is outside the application's control. A solid triangle covers
    // the letterbox too, without asking the driver to read the old frame.
    const bool proxy=vendor.usesProxy();
    const UINT extra=proxy?3*sizeof(SDL_Vertex):0;
    if(extra || (vs && is)) {
        slot.ui.reserve(gpu.Get(),vs+is+extra);
        if(vs) std::memcpy(slot.ui.cpu,f.vertices.data(),vs);
        if(is) std::memcpy(slot.ui.cpu+vs+extra,f.indices.data(),is);
        guiVertices={slot.ui.address(),vs+extra,sizeof(SDL_Vertex)};
        guiIndices={slot.ui.address()+vs+extra,is,DXGI_FORMAT_R32_UINT};
        cl->IASetVertexBuffers(0,1,&guiVertices);cl->IASetIndexBuffer(&guiIndices);
    }
    auto rtv=colours.at(current);
    transition(cl,slot.window.Get(),show,target);
    cl->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
    view({0,0,width,height});
    cl->SetPipelineState(ui.Get());
    const float colour[]={f.clear.r/255.f,f.clear.g/255.f,f.clear.b/255.f,1};
    if(proxy) {
        const SDL_FColor c={colour[0],colour[1],colour[2],colour[3]};
        const float x=-f.x/f.zoom,y=-f.y/f.zoom;
        const SDL_Vertex solid[]={{{x,y},c,{}},{{x+2*width/f.zoom,y},c,{}},{{x,y+2*height/f.zoom},c,{}}};
        std::memcpy(slot.ui.cpu+vs,solid,sizeof(solid));
        cl->DiscardResource(slot.window.Get(),nullptr);
        cl->DrawInstanced(3,1,vs/sizeof(SDL_Vertex),0);
        ++stats.draws;
    } else cl->ClearRenderTargetView(rtv,colour,0,nullptr);
    for(const auto& draw:f.batches) {
        if(draw.view) {
            if(!scene.active) continue;
            view(scene.viewport);
            cl->SetPipelineState(finalPass.Get());
            cl->DrawInstanced(3,1,0,0);
            view({0,0,width,height});
            cl->SetPipelineState(ui.Get());
        } else {
            const auto rect=f.physical(draw.clip);
            if(rect.w<1 || rect.h<1) continue;
            scissor(rect);
            cl->DrawIndexedInstanced(UINT(draw.count),1,UINT(draw.start),0,0);
        }
        ++stats.draws;
    }
}
void Direct::presentInputs(const Frame& f,Telemetry& stats) {
    auto* cl=list.Get();
    Marker marker(cl,L"MimiEnterprise / Frame generation layers");
    auto area=scene.viewport;
    if(vendor.fullFrame()) {
        // Full-size providers expect identical presentation coordinates. Keep
        // the book and the letterbox static outside the interpolation rect.
        if(!clean) clean=texture(output,width,height,sampled,frameCount+4);
        auto* window=flight[current].window.Get();
        transition(cl,window,target,copyOut);
        transition(cl,clean.Get(),sampled,copyIn);
        cl->CopyResource(clean.Get(),window);
        transition(cl,window,copyOut,target);
        transition(cl,clean.Get(),copyIn,target);
        auto rtv=colours.at(frameCount+4);
        cl->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
        view(area);cl->SetPipelineState(finalPass.Get());
        cl->DrawInstanced(3,1,0,0);++stats.draws;
        transition(cl,clean.Get(),target,sampled);
        Images image{clean.Get(),depth.Get(),motion.Get(),nullptr};
        image.backbuffer=window;
        vendor.tag(cl,image,scene,stats);
        return;
    }
    if(!clean) {
        clean=texture(output,area.w,area.h,sampled,frameCount+4);
        overlay=texture(output,area.w,area.h,sampled,frameCount+5);
    }
    auto rtv=colours.at(frameCount+4);
    transition(cl,clean.Get(),sampled,target);
    cl->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
    view({0,0,area.w,area.h});
    cl->SetPipelineState(finalPass.Get());
    cl->DrawInstanced(3,1,0,0);
    transition(cl,clean.Get(),target,sampled);
    rtv=colours.at(frameCount+5);
    transition(cl,overlay.Get(),sampled,target);
    cl->OMSetRenderTargets(1,&rtv,FALSE,nullptr);
    const float empty[4]={};
    cl->ClearRenderTargetView(rtv,empty,0,nullptr);
    cl->SetPipelineState(ui.Get());
    view({-area.x,-area.y,width,height});
    bool above=false;
    for(const auto& batch:f.batches) {
        if(batch.view) {above=true;continue;}
        if(!above) continue;
        auto rect=f.physical(batch.clip);
        SDL_Rect part{};
        if(!SDL_GetRectIntersection(&rect,&area,&part)) continue;
        part.x-=area.x;part.y-=area.y;
        scissor(part);
        cl->DrawIndexedInstanced(batch.count,1,batch.start,0,0);
        ++stats.draws;
    }
    transition(cl,overlay.Get(),target,sampled);
    Images layers{clean.Get(),depth.Get(),motion.Get(),overlay.Get()};
    layers.backbuffer=flight[current].window.Get();
    vendor.tag(cl,layers,scene,stats);
}
void Direct::submit() {
    checked(list->Close(),"完成绘图命令");
    ID3D12CommandList* submittedLists[]={list.Get()};
    queue->ExecuteCommandLists(1,submittedLists);
    checked(queue->Signal(fence.Get(),++submitted),"记录本帧完成标记");
    flight[current].done=submitted;
}
SDL_Surface* Direct::render(Frame& f,Telemetry& t,bool capture) {
    begin(f,t);
    auto& slot=flight[current];
    copyAtlas(f.atlas,slot);
    if(!f.comparison && proof) {
        slot.retained.push_back(proof);proof.Reset();lastProof.reset();
    }
    if(f.comparison && f.comparison!=lastProof.lock()) {
        if(proof) slot.retained.push_back(proof);
        const auto& a=*f.comparison;
        proof=texture(DXGI_FORMAT_R8G8B8A8_UNORM,a.w,2*a.h,copyIn);
        Upload staging;staging.set(gpu.Get(),a.rgba.data(),a.rgba.size());
        D3D12_TEXTURE_COPY_LOCATION dst{},src{};
        dst.pResource=proof.Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src.pResource=staging.memory.Get();src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Footprint={DXGI_FORMAT_R8G8B8A8_UNORM,UINT(a.w),UINT(a.h*2),1,UINT(a.stride)};
        list->CopyTextureRegion(&dst,0,0,0,&src,nullptr);
        transition(list.Get(),proof.Get(),copyIn,sampled);
        slot.retained.push_back(staging.memory);lastProof=f.comparison;
    }
    if(scene.active) {
        if(scene.changed || !geometry.vb) uploadMesh(slot);
        if(scene.mode.light>=2) buildAcceleration(slot);
    }
    describe(slot);
    bind();
    mark(1);
    if(scene.active) drawScene(t);
    else {mark(2);mark(3);}
    mark(4);
    hud(f,slot,t);
    mark(5);
    if(vendor.generating(f,scene,t)) presentInputs(f,t);
    else vendor.extent(list.Get(),slot.window.Get(),width,height);
    if(scene.active) destination^=1;
    auto* cl=list.Get();
    if(timer) {
        mark(6);
        cl->ResolveQueryData(timer.Get(),D3D12_QUERY_TYPE_TIMESTAMP,current*stamps,stamps,slot.sampling.Get(),0);
        slot.timed=true;
    }
    auto* window=slot.window.Get();
    if(!capture) {
        transition(cl,window,target,show);
        submit();
        return nullptr;
    }
    const auto desc=window->GetDesc();
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT layout{};
    UINT64 bytes=0;
    gpu->GetCopyableFootprints(&desc,0,1,0,&layout,nullptr,nullptr,&bytes);
    auto copy=buffer(gpu.Get(),bytes,D3D12_HEAP_TYPE_READBACK,copyIn);
    D3D12_TEXTURE_COPY_LOCATION source{},out{};
    source.pResource=window;source.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    out.pResource=copy.Get();out.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    out.PlacedFootprint=layout;
    transition(cl,window,target,copyOut);
    cl->CopyTextureRegion(&out,0,0,0,&source,nullptr);
    transition(cl,window,copyOut,show);
    submit();
    wait(slot.done);
    unsigned char* data=nullptr;
    checked(copy->Map(0,nullptr,reinterpret_cast<void**>(&data)),"读取实际渲染图像");
    auto* result=SDL_CreateSurface(width,height,SDL_PIXELFORMAT_RGBA32);
    if(result) {
        for(int i=0;i<height;++i)
            std::memcpy(static_cast<unsigned char*>(result->pixels)+i*result->pitch,
                        data+layout.Offset+i*layout.Footprint.RowPitch,width*4);
    }
    D3D12_RANGE empty{};
    copy->Unmap(0,&empty);
    return result;
}
void Direct::diagnostics() {
    const UINT64 count=messages->GetNumStoredMessagesAllowedByRetrievalFilter();
    if(!count) return;
    bool failed=false;
    std::vector<char> bytes;
    for(UINT64 i=0;i<count;++i) {
        SIZE_T size=0;
        checked(messages->GetMessage(i,nullptr,&size),"读取调试消息长度");
        bytes.resize(size);
        auto* msg=reinterpret_cast<D3D12_MESSAGE*>(bytes.data());
        checked(messages->GetMessage(i,msg,&size),"读取调试消息");
        if(msg->Severity>D3D12_MESSAGE_SEVERITY_WARNING) continue;
        failed|=msg->Severity<=D3D12_MESSAGE_SEVERITY_ERROR;
        std::fprintf(stderr,"D3D12 %s #%d: %s\n",msg->Severity==D3D12_MESSAGE_SEVERITY_WARNING?"warning":"error",
                     int(msg->ID),msg->pDescription);
    }
    messages->ClearStoredMessages();
    if(failed) throw std::runtime_error("D3D12 调试层发现错误，详见标准错误输出。");
}
void Direct::present() {
    vendor.beforePresent();
    const auto hr=chain->Present(sync?1:0,!sync && tearing?DXGI_PRESENT_ALLOW_TEARING:0);
    vendor.afterPresent(*meter);
    if(messages) diagnostics();
    if(FAILED(hr)) {
        checked(gpu->GetDeviceRemovedReason(),"显卡已重置，可用 --compat 重启");
        checked(hr,"绘制 Direct3D 窗口");
    }
}
} // namespace

std::unique_ptr<Device> createDevice(SDL_Window* window,Telemetry& telemetry) {
    auto driver=std::make_unique<Direct>();
    driver->init(window,telemetry);
    telemetry.caps.ray=bool(driver->tracing);
    telemetry.caps.fullPath=telemetry.caps.ray && bool(driver->primary);
    auto& c=telemetry.caps;
    c.fastRay=c.ray && (c.uma ? c.armNvidia && c.memoryMiB>=5000 && !smallSystem(c) :
                         c.dedicatedMiB>=8500);
    return driver;
}
}} // namespace gui::gfx
