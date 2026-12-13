#include "canvas.hpp"

#include <cmath>
#include <cstring>
#include <stdexcept>

namespace gui { namespace gfx {
namespace {
SDL_FColor tint(SDL_Color c) {return {c.r/255.f,c.g/255.f,c.b/255.f,c.a/255.f};}
}

void Board::clear() {
    if(pixels.empty()) pixels.resize(std::size_t(width)*height);
    left=top=row=0;
}

Image Board::append(SDL_Surface* s) {
    if(!s || s->w<1 || s->h<1) return {};
    if(left+s->w+2>width) {top+=row;left=row=0;}
    if(s->w+2>width || top+s->h+2>height)
        return {}; // pathological unwrapped strings must never overrun the atlas
    SDL_Surface* rgba=SDL_ConvertSurface(s,SDL_PIXELFORMAT_RGBA32);
    if(!rgba) return {};
    Image result{nullptr,left+1,top+1,s->w,s->h};
    auto* p=&pixels[top*width+left];
    std::memset(p,0,s->w+2);
    std::memset(p+(s->h+1)*width,0,s->w+2);
    for(int j=0;j<s->h;++j) {
        auto* src=static_cast<unsigned char*>(rgba->pixels)+j*rgba->pitch+3;
        auto* dst=p+(j+1)*width;
        dst[0]=dst[s->w+1]=0;
        for(int i=0;i<s->w;++i) dst[i+1]=src[i*4];
    }
    SDL_DestroySurface(rgba);
    left+=s->w+2;row=std::max(row,s->h+2);
    dirtyBegin=std::min(dirtyBegin,top);
    dirtyEnd=std::max(dirtyEnd,top+s->h+2);
    return result;
}

Canvas::~Canvas() {
    device_.reset();
    if(fallback_) SDL_DestroyRenderer(fallback_);
}

bool Canvas::open(SDL_Window* window,const char* requested,bool compat,Telemetry& meter,std::string& error) {
    window_=window;
    telemetry_=&meter;
    auto& c=meter.caps;
    c.systemMiB=SDL_GetSystemRAM();
#ifdef MIMI_NATIVE
    if(!compat) try {
        device_=createDevice(window,meter);
        api_=requested;
        c.native=true;
        f_.atlas.clear();
        return true;
    } catch(const std::exception& why) {
        device_.reset();
        c=GraphicsCapabilities{};
        c.systemMiB=SDL_GetSystemRAM();
        c.reason=why.what();
        SDL_Log("Native scene unavailable: %s",why.what());
    }
    else c.reason="启动参数指定了兼容渲染";
#else
    (void)compat;
    c.reason="此构建使用轻量兼容渲染";
#endif
    fallback_=SDL_CreateRenderer(window,requested);
    if(!fallback_) {
        error=c.reason+"。无法启动 SDL 渲染器 · "+SDL_GetError();
        return false;
    }
    SDL_SetRenderDrawBlendMode(fallback_,SDL_BLENDMODE_BLEND);
    api_=SDL_GetRendererName(fallback_)?SDL_GetRendererName(fallback_):"未知";
    c.api="SDL3 · "+api_;
    if(requested && api_!=requested) {error="指定的 SDL 驱动未启动";return false;}
    return true;
}

void Canvas::resize(int width,int height) {
    if(fallback_) {
        if(!SDL_SetRenderLogicalPresentation(fallback_,width,height,SDL_LOGICAL_PRESENTATION_LETTERBOX))
            throw std::runtime_error(SDL_GetError());
        return;
    }
    f_.w=width;f_.h=height;
    int w,h;
    if(outputSize(&w,&h) && w>0 && h>0) {
        f_.outW=w;f_.outH=h;
        f_.zoom=std::min(w/float(width),h/float(height));
        f_.x=(w-width*f_.zoom)*.5f;f_.y=(h-height*f_.zoom)*.5f;
    }
}
bool Canvas::outputSize(int* w,int* h) const {
    return fallback_?SDL_GetRenderOutputSize(fallback_,w,h):SDL_GetWindowSizeInPixels(window_,w,h);
}
bool Canvas::fromWindow(float x,float y,float* u,float* v) const {
    if(fallback_) return SDL_RenderCoordinatesFromWindow(fallback_,x,y,u,v);
    int w,h;
    if(!SDL_GetWindowSize(window_,&w,&h) || w<=0 || h<=0) return false;
    *u=(x*f_.outW/w-f_.x)/f_.zoom; *v=(y*f_.outH/h-f_.y)/f_.zoom;
    return true;
}
bool Canvas::toWindow(float u,float v,float* x,float* y) const {
    if(fallback_) return SDL_RenderCoordinatesToWindow(fallback_,u,v,x,y);
    int w,h;
    if(!SDL_GetWindowSize(window_,&w,&h)) return false;
    *x=(f_.x+u*f_.zoom)*w/f_.outW;*y=(f_.y+v*f_.zoom)*h/f_.outH;
    return true;
}
bool Canvas::convert(SDL_Event* e) {
    if(fallback_) return SDL_ConvertEventToRenderCoordinates(fallback_,e);
    if(e->type==SDL_EVENT_MOUSE_MOTION) {
        auto& m=e->motion;
        return fromWindow(m.x,m.y,&m.x,&m.y);
    }
    auto& b=e->button;
    return fromWindow(b.x,b.y,&b.x,&b.y);
}

SDL_Rect Canvas::clip() const {
    SDL_Rect r=clip_;
    if(fallback_) SDL_GetRenderClipRect(fallback_,&r);
    return r;
}
bool Canvas::clipped() const {return fallback_?SDL_RenderClipEnabled(fallback_):clipped_;}
void Canvas::clip(const SDL_Rect* c) {
    if(fallback_) SDL_SetRenderClipRect(fallback_,c);
    clipped_=bool(c);
    clip_=c?*c:SDL_Rect{0,0,f_.w,f_.h};
}
bool Canvas::recycle() const {return native() && f_.atlas.top+f_.atlas.row>Board::height*2/3;}
void Canvas::begin(const Preferences& p,int week,SDL_Color color) {
    rendered_=false;
    clip(nullptr);
    if(fallback_) {
        outputSize(&telemetry_->outputW,&telemetry_->outputH);
        telemetry_->internalW=telemetry_->outputW;telemetry_->internalH=telemetry_->outputH;
        if(sync_!=p.vsync) {sync_=p.vsync;SDL_SetRenderVSync(fallback_,sync_);}
        SDL_SetRenderDrawColor(fallback_,color.r,color.g,color.b,color.a);
        SDL_RenderClear(fallback_);
        return;
    }
    if(recycle()) f_.atlas.clear();
    f_.batches.clear();f_.vertices.clear();f_.indices.clear();
    f_.comparison.reset();
    f_.clear=color;f_.options=p;
    f_.view={};
    f_.view.week=week;
}

void Canvas::batch(int count,bool view) {
    if(!view && !f_.batches.empty()) {
        auto& prev=f_.batches.back();
        if(!prev.view && SDL_RectsEqual(&prev.clip,&clip_)) {prev.count+=count;return;}
    }
    f_.batches.push_back({clip_,int(f_.indices.size()),count,view});
}
bool Canvas::scene(SDL_FRect area,SDL_FRect viewport,const MapView& map,float time) {
    if(!device_) return false;
    f_.view={area,viewport,map,time,f_.view.week};
    batch(0,true);
    return true;
}

Image Canvas::createText(SDL_Surface* s) {
    if(!fallback_) return f_.atlas.append(s);
    SDL_Texture* t=SDL_CreateTextureFromSurface(fallback_,s);
    if(!t) return {};
    SDL_SetTextureScaleMode(t,SDL_SCALEMODE_LINEAR);
    return {t,0,0,t->w,t->h};
}
void Canvas::text(const Image& image,SDL_Color c,SDL_FRect r) {
    if(fallback_) {
        SDL_SetTextureColorMod(image.texture,c.r,c.g,c.b);
        SDL_SetTextureAlphaMod(image.texture,c.a);
        SDL_RenderTexture(fallback_,image.texture,nullptr,&r);
        return;
    }
    const float x=image.x/float(Board::width),y=image.y/float(Board::height);
    const float u=x+image.w/float(Board::width),v=y+image.h/float(Board::height);
    const auto t=tint(c);
    const SDL_Vertex quad[]={{{r.x,r.y},t,{x,y}},{{r.x+r.w,r.y},t,{u,y}},
                              {{r.x+r.w,r.y+r.h},t,{u,v}},{{r.x,r.y+r.h},t,{x,v}}};
    static const int ids[]={0,1,2,0,2,3};
    geometry(quad,4,ids,6);
}
void Canvas::fill(SDL_FRect r,SDL_Color c) {
    if(fallback_) {
        SDL_SetRenderDrawColor(fallback_,c.r,c.g,c.b,c.a);
        SDL_RenderFillRect(fallback_,&r);
        return;
    }
    const auto t=tint(c);
    const SDL_Vertex q[]={{{r.x,r.y},t,{}},{{r.x+r.w,r.y},t,{}},
                          {{r.x+r.w,r.y+r.h},t,{}},{{r.x,r.y+r.h},t,{}}};
    static const int ids[]={0,1,2,0,2,3};
    geometry(q,4,ids,6);
}
void Canvas::geometry(const SDL_Vertex* v,int n,const int* ids,int count) {
    if(fallback_) {SDL_RenderGeometry(fallback_,nullptr,v,n,ids,count);return;}
    if(!ids) count=n;
    batch(count);
    int base=int(f_.vertices.size());
    f_.vertices.insert(f_.vertices.end(),v,v+n);
    auto at=f_.indices.size();
    f_.indices.resize(at+count);
    for(int i=0;i<count;++i) f_.indices[at+i]=base+(ids?ids[i]:i);
}
bool Comparison::store(SDL_Surface* s,SDL_Rect crop,int index) {
    if(!s || index<0 || index>1 || crop.x<0 || crop.y<0 || crop.w<=0 || crop.h<=0 ||
        crop.x+crop.w>s->w || crop.y+crop.h>s->h || crop.w>8192 || crop.h>4096) return false;
    if(index==0) {
        w=crop.w;h=crop.h;stride=(w*4+255)&~255;
        rgba.resize(std::size_t(stride)*h*2);
    }
    if(w!=crop.w || h!=crop.h) return false;
    auto* src=static_cast<unsigned char*>(s->pixels)+crop.y*s->pitch+crop.x*4;
    return SDL_ConvertPixels(w,h,s->format,src,s->pitch,SDL_PIXELFORMAT_RGBA32,
                             rgba.data()+index*h*stride,stride);
}
void Canvas::compare(const std::shared_ptr<Comparison>& images,SDL_FRect r,float split,float zoom,float cx,float cy) {
    if(!device_ || !images || images->rgba.empty()) return;
    f_.comparison=images;
    for(int i=0;i<2;++i) {
        const float l=i?split:0.f,u=i?1.f:split;
        const float x=r.x+r.w*l,y=r.y,a=r.x+r.w*u,b=r.y+r.h;
        const float s=2+cx+(l-.5f)/zoom,e=2+cx+(u-.5f)/zoom;
        const float v=(i+cy-.5f/zoom)*.5f,t=(i+cy+.5f/zoom)*.5f;
        const SDL_FColor white{1,1,1,1};
        const SDL_Vertex quad[]={{{x,y},white,{s,v}},{{a,y},white,{e,v}},
                                  {{a,b},white,{e,t}},{{x,b},white,{s,t}}};
        static const int ids[]={0,1,2,0,2,3};
        geometry(quad,4,ids,6);
    }
}
SDL_Surface* Canvas::read() {
    if(fallback_) return SDL_RenderReadPixels(fallback_,nullptr);
    // Converge the current view before readback. Replay the immutable draw
    // list, never events, animation time or a session command.
    if(f_.view.clip.w>0) for(int n=0;n<7;++n) {
        device_->render(f_,*telemetry_,false);
        device_->present();
        if(!telemetry_->warming) break;
    }
    auto result=device_->render(f_,*telemetry_,true);
    rendered_=true;
    return result;
}
void Canvas::present() {
    if(fallback_) {
        if(!SDL_RenderPresent(fallback_)) throw std::runtime_error(SDL_GetError());
        return;
    }
    if(!rendered_) device_->render(f_,*telemetry_,false);
    device_->present();
}
}} // namespace gui::gfx
