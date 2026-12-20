#pragma once
#include "preferences.hpp"
#include "../places.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <vector>

namespace gui { namespace gfx {
#ifdef __APPLE__
// An interactive window may also be hidden at startup. Only a deliberate
// test probe may opt out of creating the CAMetalLayer for its lifetime.
constexpr char BackgroundProbe[]="MimiEnterprise.backgroundProbe";
#endif

// The UI and the diorama share a window, present and colour pipeline. Text is
// sampled at output resolution only, after any scene reconstruction.
struct Image {
    SDL_Texture* texture=nullptr;
    int x=0,y=0,w=0,h=0;
};
struct Draw {
    SDL_Rect clip;
    int start,count;
    bool view;
};
struct Board {
    static constexpr int width=8192, height=4096;
    std::vector<unsigned char> pixels;
    int left=0,top=0,row=0;
    int dirtyBegin=height,dirtyEnd=0;
    void clear();
    Image append(SDL_Surface*);
};
struct View {
    SDL_FRect area,clip;
    MapView map;
    float time;
    int week;
};
// Two immutable RGBA captures stacked vertically. The divider only changes
// the UVs of two quads. Neither scene is rendered again while inspecting.
struct Comparison {
    int w=0,h=0,stride=0;
    std::vector<unsigned char> rgba;
    bool store(SDL_Surface*,SDL_Rect crop,int index);
};
struct Frame {
    int w=1,h=1,outW=1,outH=1;
    float zoom=1,x=0,y=0;
    SDL_Color clear{};
    Preferences options;
    View view{};
    std::vector<SDL_Vertex> vertices;
    std::vector<int> indices;
    std::vector<Draw> batches;
    Board atlas;
    std::shared_ptr<Comparison> comparison;
    SDL_Rect physical(SDL_Rect r) const;
};
inline SDL_Rect Frame::physical(SDL_Rect r) const {
    auto px=[&](int u){return std::max(0,std::min(outW,int(std::round(x+zoom*u))));};
    auto py=[&](int v){return std::max(0,std::min(outH,int(std::round(y+zoom*v))));};
    return {px(r.x),py(r.y),px(r.x+r.w)-px(r.x),py(r.y+r.h)-py(r.y)};
}

class Device {
public:
    virtual ~Device()=default;
    virtual void beforeInput() {}
    virtual SDL_Surface* render(Frame& f,Telemetry& stats,bool capture)=0;
    virtual void present()=0;
};

class Canvas {
public:
    ~Canvas();
    bool open(SDL_Window*,const char* backend,bool compat,Telemetry&,std::string& error);
    const std::string& name() const {return api_;}
    SDL_Renderer* sdl() const {return fallback_;}
    bool native() const {return bool(device_);}
    void beforeInput() {if(device_) device_->beforeInput();}
    void resize(int width,int height,int outputWidth,int outputHeight);
    bool outputSize(int*,int*) const;
    bool fromWindow(float x,float y,float* u,float* v) const;
    bool toWindow(float u,float v,float* x,float* y) const;
    bool convert(SDL_Event*);
    bool clipped() const;
    SDL_Rect clip() const;
    void clip(const SDL_Rect*);
    void begin(const Preferences&,int week,SDL_Color);
    bool scene(SDL_FRect area,SDL_FRect clip,const MapView& map,float time);
    bool recycle() const;
    Image createText(SDL_Surface*);
    void text(const Image&,SDL_Color,SDL_FRect);
    void fill(SDL_FRect,SDL_Color);
    void geometry(const SDL_Vertex*,int,const int*,int);
    const View& lastView() const {return f_.view;}
    SDL_Rect pixels(SDL_FRect r) const {return f_.physical({int(r.x),int(r.y),int(std::ceil(r.w)),int(std::ceil(r.h))});}
    void compare(const std::shared_ptr<Comparison>& images,SDL_FRect area,float split,float zoom,float cx,float cy);
    SDL_Surface* read();
    void present();
private:
    void batch(int count,bool view=false);
    SDL_Window* window_=nullptr;
    SDL_Renderer* fallback_=nullptr;
    Telemetry* telemetry_=nullptr;
    std::unique_ptr<Device> device_;
    Frame f_;
    std::string api_;
    bool clipped_=false,rendered_=false;
    int sync_=-1;
    SDL_Rect clip_{};
};
std::unique_ptr<Device> createDevice(SDL_Window*,Telemetry&);

}} // namespace gui::gfx
