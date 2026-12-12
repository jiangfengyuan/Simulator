#pragma once
#include "vendor.hpp"
#include <cstring>

// SDK files live in separate, version-pinned directories next to the exe.
namespace gui { namespace gfx {
inline std::wstring sdkDirectory(const wchar_t* name) {
    std::wstring exe(32768,0);
    DWORD n=GetModuleFileNameW(nullptr,exe.data(),DWORD(exe.size()));
    if(!n || n==exe.size()) return {};
    exe.resize(n);
    return exe.substr(0,exe.find_last_of(L"\\")+1)+L"vendor\\"+name;
}
struct Library {
    HMODULE dll=nullptr;
    ~Library() {if(dll) FreeLibrary(dll);}
    bool open(const std::wstring& dir,const wchar_t* name) {
        if(dir.empty()) return false;
        dll=LoadLibraryExW((dir+L"\\"+name).c_str(),nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_APPLICATION_DIR);
        return dll!=nullptr;
    }
    template<class F> bool load(const char* name,F*& out) {
        auto ptr=GetProcAddress(dll,name);
        static_assert(sizeof(ptr)==sizeof(out));
        std::memcpy(&out,&ptr,sizeof(ptr));
        return out!=nullptr;
    }
};

struct Presentation {
    ID3D12Device* device;
    ID3D12CommandQueue* queue;
    IDXGIFactory4* factory;
    HWND hwnd;
    DXGI_SWAP_CHAIN_DESC1 description;
};

// Only one provider can own the swap chain. The provider receives the same
// depth/motion/colour and explicit UI boundary as the native composition.
struct FrameProvider {
    virtual ~FrameProvider()=default;
    virtual IDXGISwapChain3* open(Presentation&)=0;
    virtual int maxMultiplier() const {return 2;}
    virtual void release(bool final)=0;
    virtual void begin() {}
    virtual void submit() {}
    virtual bool ready(const Frame&,const Scene&,Telemetry&)=0;
    virtual void encode(ID3D12GraphicsCommandList*,Images,const Scene&,Telemetry&)=0;
    virtual void presenting() {}
    virtual void presented(Telemetry&)=0;
};
std::unique_ptr<FrameProvider> amdProvider();
std::unique_ptr<FrameProvider> intelProvider();
}} // namespace gui::gfx
