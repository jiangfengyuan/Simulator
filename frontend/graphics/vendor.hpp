#pragma once
#include "scene.hpp"
#include <d3d12.h>
#include <dxgi1_6.h>

namespace gui { namespace gfx {
struct Images {
    ID3D12Resource *colour,*depth,*velocity,*output;
    ID3D12Resource* guides[4]{};
    ID3D12Resource* backbuffer=nullptr;
};
class Vendor {
public:
    Vendor();
    ~Vendor();
    void attach(ID3D12Device*,DXGI_ADAPTER_DESC1&,Telemetry&);
    void attachPresentation(IDXGIFactory4*&,ID3D12Device*&);
    IDXGISwapChain3* swapchain(ID3D12CommandQueue*,IDXGIFactory4*,HWND,DXGI_SWAP_CHAIN_DESC1,Telemetry&);
    bool fullFrame() const;
    bool usesProxy() const;
    void release(bool final);
    void frameStart();
    void submission();
    void extent(ID3D12GraphicsCommandList*,ID3D12Resource*,int,int);
    void beforePresent();
    void afterPresent(Telemetry&);
    bool generating(const Frame&,const Scene&,Telemetry&);
    void tag(ID3D12GraphicsCommandList*,Images,const Scene&,Telemetry&);
    void plan(Scene&,Telemetry&);
    // resume only selects an already initialized context. The remaining
    // lifecycle methods must be called with the direct queue drained.
    bool resume(const Technique&);
    bool hasSpare() const;
    void discardSpare();
    void configure(Scene&,Telemetry&,bool keepPrevious);
    bool upscale(ID3D12GraphicsCommandList*,Images,const Scene&,Telemetry&);
private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
}} // namespace gui::gfx
