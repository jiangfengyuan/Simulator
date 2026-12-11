// Standalone Windows 10+ diagnostic. Link only this executable to dxgi and d3d12.
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstring>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {
bool check(HRESULT hr, const char* operation) {
    if (SUCCEEDED(hr)) return true;
    std::fprintf(stderr, "  %s failed (HRESULT 0x%08lX)\n", operation,
                 static_cast<unsigned long>(hr));
    return false;
}

void printAdapter(const DXGI_ADAPTER_DESC1& desc) {
    char name[512]{};
    WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name),
                        nullptr, nullptr);
    std::printf("%s [%s, vendor %04X, device %04X]\n",
                name, (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) ? "software" : "hardware",
                desc.VendorId, desc.DeviceId);
}

D3D12_HEAP_PROPERTIES heap(D3D12_HEAP_TYPE type) {
    D3D12_HEAP_PROPERTIES properties{};
    properties.Type = type;
    properties.CreationNodeMask = properties.VisibleNodeMask = 1;
    return properties;
}

bool probe(IDXGIAdapter1* adapter) {
    ComPtr<ID3D12Device> device;
    if (!check(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)),
               "D3D12CreateDevice (minimum feature level 11_0)")) return false;
    D3D12_COMMAND_QUEUE_DESC queueDesc{};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    ComPtr<ID3D12CommandQueue> queue;
    if (!check(device->CreateCommandQueue(&queueDesc,IID_PPV_ARGS(&queue)),
               "CreateCommandQueue(DIRECT)")) return false;

    const UINT side = 4;
    D3D12_RESOURCE_DESC tex{};
    tex.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    tex.Width = tex.Height = side;
    tex.DepthOrArraySize = tex.MipLevels = 1;
    tex.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    tex.SampleDesc.Count = 1;
    tex.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    D3D12_CLEAR_VALUE clear{};
    clear.Format = tex.Format;
    clear.Color[0] = clear.Color[2] = clear.Color[3] = 1.0f;
    auto gpuHeap = heap(D3D12_HEAP_TYPE_DEFAULT);
    ComPtr<ID3D12Resource> target;
    if (!check(device->CreateCommittedResource(&gpuHeap,D3D12_HEAP_FLAG_NONE,&tex,
               D3D12_RESOURCE_STATE_RENDER_TARGET,&clear,IID_PPV_ARGS(&target)),
               "CreateCommittedResource(render target)")) return false;
    D3D12_DESCRIPTOR_HEAP_DESC rtvDesc{};
    rtvDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtvDesc.NumDescriptors = 1;
    ComPtr<ID3D12DescriptorHeap> rtv;
    if (!check(device->CreateDescriptorHeap(&rtvDesc,IID_PPV_ARGS(&rtv)),
               "CreateDescriptorHeap(RTV)")) return false;
    const auto handle = rtv->GetCPUDescriptorHandleForHeapStart();
    device->CreateRenderTargetView(target.Get(),nullptr,handle);

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    UINT64 bytes = 0;
    device->GetCopyableFootprints(&tex,0,1,0,&footprint,nullptr,nullptr,&bytes);
    if (!bytes || bytes > 65536) {
        std::fputs("  Invalid readback footprint for a 4x4 texture.\n",stderr);
        return false;
    }
    D3D12_RESOURCE_DESC buffer{};
    buffer.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    buffer.Width = bytes;
    buffer.Height = buffer.DepthOrArraySize = buffer.MipLevels = 1;
    buffer.SampleDesc.Count = 1;
    buffer.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    auto cpuHeap = heap(D3D12_HEAP_TYPE_READBACK);
    ComPtr<ID3D12Resource> readback;
    if (!check(device->CreateCommittedResource(&cpuHeap,D3D12_HEAP_FLAG_NONE,&buffer,
               D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&readback)),
               "CreateCommittedResource(readback)")) return false;

    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> commands;
    if (!check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
               IID_PPV_ARGS(&allocator)), "CreateCommandAllocator") ||
        !check(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,allocator.Get(),
               nullptr,IID_PPV_ARGS(&commands)), "CreateCommandList")) return false;
    commands->ClearRenderTargetView(handle,clear.Color,0,nullptr);
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = target.Get();
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
    commands->ResourceBarrier(1,&barrier);
    D3D12_TEXTURE_COPY_LOCATION src{}, dest{};
    src.pResource = target.Get();
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    dest.pResource = readback.Get();
    dest.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dest.PlacedFootprint = footprint;
    commands->CopyTextureRegion(&dest,0,0,0,&src,nullptr);
    if (!check(commands->Close(), "Close command list")) return false;
    ComPtr<ID3D12Fence> fence;
    if (!check(device->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)),
               "CreateFence")) return false;
    ID3D12CommandList* submit[] = {commands.Get()};
    queue->ExecuteCommandLists(1,submit);
    if (!check(queue->Signal(fence.Get(),1),"Signal fence")) return false;
    const auto start = GetTickCount64();
    for (;;) {
        const auto done = fence->GetCompletedValue();
        if (done == ~UINT64(0)) {
            std::fputs("  Device removed while waiting for the copy.\n",stderr);
            check(device->GetDeviceRemovedReason(), "GetDeviceRemovedReason");
            return false;
        }
        if (done >= 1) break;
        if (GetTickCount64()-start >= 8000) {
            std::fputs("  GPU fence timed out after 8 seconds.\n",stderr);
            // Exit the diagnostic with its resources still alive in case work is pending.
            std::fflush(nullptr);
            ExitProcess(1);
        }
        Sleep(5);
    }
    void* mapped = nullptr;
    D3D12_RANGE readRange{0,static_cast<SIZE_T>(bytes)};
    if (!check(readback->Map(0,&readRange,&mapped), "Map readback buffer")) return false;
    const unsigned char rgba[] = {255,0,255,255};
    bool match = true;
    for (UINT y = 0; y < side && match; ++y) {
        const auto* row = static_cast<const unsigned char*>(mapped) +
            static_cast<SIZE_T>(footprint.Offset) + y * footprint.Footprint.RowPitch;
        for (UINT x = 0; x < side; ++x) {
            if (std::memcmp(row+4*x,rgba,sizeof(rgba))) {
                std::fprintf(stderr,"  Pixel (%u,%u) did not match the clear color.\n",x,y);
                match = false;
                break;
            }
        }
    }
    D3D12_RANGE noWrites{0,0};
    readback->Unmap(0,&noWrites);
    return match;
}
} // namespace

int main(int argc, char** argv) {
    const bool warp = argc == 2 && std::strcmp(argv[1],"--warp") == 0;
    if (argc != 1 && !warp) {
        std::fputs("Usage: dx12_probe [--warp]\n",stderr);
        return 2;
    }
    ComPtr<IDXGIFactory4> factory;
    if (!check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)), "CreateDXGIFactory1(DXGI 1.4)"))
        return 1;
    std::vector<ComPtr<IDXGIAdapter1>> hardware;
    for (UINT n = 0; ; ++n) {
        ComPtr<IDXGIAdapter1> adapter;
        const HRESULT hr = factory->EnumAdapters1(n,&adapter);
        if (hr == DXGI_ERROR_NOT_FOUND) break;
        if (!check(hr,"EnumAdapters1")) return 1;
        DXGI_ADAPTER_DESC1 desc{};
        if (!check(adapter->GetDesc1(&desc),"GetDesc1")) return 1;
        std::printf("Adapter %u: ",n);
        printAdapter(desc);
        if (!(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) hardware.push_back(adapter);
    }
    if (warp) {
        ComPtr<IDXGIAdapter1> adapter;
        if (!check(factory->EnumWarpAdapter(IID_PPV_ARGS(&adapter)), "EnumWarpAdapter")) return 1;
        std::puts("Testing WARP software rendering.");
        if (!probe(adapter.Get())) return 1;
    } else {
        bool passed = false;
        for (const auto& adapter : hardware) {
            DXGI_ADAPTER_DESC1 desc{};
            if (!check(adapter->GetDesc1(&desc),"GetDesc1")) return 1;
            std::printf("Testing hardware: ");
            printAdapter(desc);
            if (probe(adapter.Get())) { passed = true; break; }
        }
        if (!passed) {
            std::fputs("No hardware adapter passed. Use --warp to test software separately.\n",stderr);
            return 1;
        }
    }
    std::printf("PASS (%s): D3D12 DIRECT queue cleared and read back all 16 RGBA pixels.\n",
                warp ? "WARP software" : "hardware");
    return 0;
}
