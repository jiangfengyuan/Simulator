#include "renderer.hpp"
#include "save.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace gui {
namespace {
constexpr float Pi=3.141592654f;
SDL_FColor tint(Color c) { return {c.r/255.f,c.g/255.f,c.b/255.f,c.a/255.f}; }

void corners(Rect r,float radius,std::vector<Point>& points,std::vector<Point>& normals) {
    radius=std::max(0.f,std::min({radius,r.w/2,r.h/2}));
    const float xs[]={r.x+radius,r.x+r.w-radius,r.x+r.w-radius,r.x+radius};
    const float ys[]={r.y+radius,r.y+radius,r.y+r.h-radius,r.y+r.h-radius};
    const int n=std::min(16,std::max(3,static_cast<int>(radius*.45f)));
    for(int k=0;k<4;++k) for(int j=0;j<=n;++j) {
        const float a=Pi*(1+.5f*(k+static_cast<float>(j)/n));
        const Point u{std::cos(a),std::sin(a)};
        points.push_back({xs[k]+radius*u.x,ys[k]+radius*u.y});
        normals.push_back(u);
    }
}
}

Renderer::Renderer(gfx::Canvas* renderer,const std::string& assetDirectory,int textScale)
    : renderer_(renderer),textScale_(textScale) {
    if (!TTF_Init()) {
        error_ = std::string("SDL_ttf 初始化失败 ")+SDL_GetError();
        return;
    }
    const char* han[]={"SourceHanSansSC-Regular.otf","SourceHanSansSC-Medium.otf","SourceHanSerifCN-Bold.otf"};
    const char* latin[]={"IBMPlexSans-Regular.otf","IBMPlexSans-SemiBold.otf","SourceSerif4-Semibold.otf"};
    auto open=[&](Font& target,const char* filename) {
        target.reset(TTF_OpenFont((assetDirectory+"/"+filename).c_str(),16.f));
        if(!target) error_=std::string("无法加载字体 ")+filename+"  "+SDL_GetError();
        return bool(target);
    };
    for(size_t i=0;i<base_.size();++i) {
        if(!open(base_[i].latin,latin[i]) || !open(base_[i].han,han[i])) return;
    }
    ready_=true;
}

void Renderer::resetTextures() {
    if(sceneBuffer_) SDL_DestroyTexture(sceneBuffer_);
    sceneBuffer_=nullptr;
    for(auto& p:textTextures_) if(p.second.image.texture) SDL_DestroyTexture(p.second.image.texture);
    textTextures_.clear();
}

Renderer::~Renderer() {
    resetTextures();
    fonts_.clear();
    for(auto& pair:base_) { pair.latin.reset(); pair.han.reset(); }
    TTF_Quit();
}

void Renderer::setTextScale(int percent) { textScale_=std::max(100,std::min(200,percent)); }
void Renderer::setDensity(float density) { density_=std::max(.5f,std::min(3.f,density)); }

void Renderer::beginFrame() {
    ++frame_;
    if(renderer_->recycle()) resetTextures();
    // Never evict textures being used by this frame's batched draws.
    if (textTextures_.size()>640 || frame_%180==0) {
        for(auto it=textTextures_.begin();it!=textTextures_.end();) {
            if(it->second.seen+2<frame_) {
                if(it->second.image.texture) SDL_DestroyTexture(it->second.image.texture);
                it=textTextures_.erase(it);
            } else ++it;
        }
    }
}

void Renderer::clip(Rect rect) {
    SDL_Rect c={int(rect.x),int(rect.y),int(rect.w),int(rect.h)};
    renderer_->clip(&c);
}
void Renderer::clearClip() { renderer_->clip(nullptr); }

int Renderer::pixels(int size) const {
    return std::max(10,int(std::round(size*textScale_*.01f*density_)));
}

TTF_Font* Renderer::font(int px,Face role) {
    const auto key=std::make_pair(px,role);
    auto it=fonts_.find(key);
    if(it!=fonts_.end()) {
        it->second.seen=frame_;
        return it->second.latin.get();
    }
    if(fonts_.size()>=64) {
        auto stale=std::min_element(fonts_.begin(),fonts_.end(),[](const auto& a,const auto& b){
            return a.second.seen<b.second.seen;
        });
        fonts_.erase(stale);
    }
    const auto& base=base_[size_t(role)];
    FontPair pair;
    auto sized=[px](TTF_Font* original,float scale) {
        Font result(TTF_CopyFont(original));
        if(!result || !TTF_SetFontSize(result.get(),px*scale)) throw std::runtime_error(SDL_GetError());
        TTF_SetFontHinting(result.get(),TTF_HINTING_LIGHT);
        return result;
    };
    pair.han=sized(base.han.get(),1.f);
    pair.latin=sized(base.latin.get(),role==Face::Display?1.f:1.07f);
    // The same shaping path measures, wraps, truncates and draws mixed text.
    // Start with Plex for tabular figures. Han faces cover the Chinese spans.
    if(!TTF_AddFallbackFont(pair.latin.get(),pair.han.get())) throw std::runtime_error(SDL_GetError());
    if(role==Face::Display) {
        // The regional serif intentionally covers fewer rare names than the
        // pan-CJK sans. Keep these legible when used in a company heading.
        pair.extra=sized(base_[size_t(Face::Emphasis)].han.get(),1.f);
        if(!TTF_AddFallbackFont(pair.latin.get(),pair.extra.get())) throw std::runtime_error(SDL_GetError());
    }
    pair.seen=frame_;
    return fonts_.emplace(key,std::move(pair)).first->second.latin.get();
}

Size Renderer::measure(const std::string& value,int size,int wrap,bool bold) {
    return extent(value,pixels(size),wrap,bold?Face::Emphasis:Face::Body);
}
Size Renderer::measureHeading(const std::string& value,int size) {
    return extent(value,pixels(size),0,Face::Display);
}
Size Renderer::extent(const std::string& value,int px,int wrap,Face role) {
    if(value.empty()) return {};
    TTF_Font* face=font(px,role);
    int w=0,h=0;
    if(wrap>0) TTF_GetStringSizeWrapped(face,value.c_str(),value.size(),int(wrap*density_),&w,&h);
    else TTF_GetStringSize(face,value.c_str(),value.size(),&w,&h);
    return {int(std::ceil(w/density_)),int(std::ceil(h/density_))};
}

const gfx::Image* Renderer::textTexture(const std::string& value,int px,int wrap,Face role) {
    const int limit=int(wrap*density_);
    const auto key=std::to_string(px*4+int(role))+"/"+std::to_string(limit)+"/"+value;
    auto it=textTextures_.find(key);
    if(it!=textTextures_.end()) { it->second.seen=frame_; return &it->second.image; }
    TTF_Font* face=font(px,role);
    auto* surface=limit>0
        ? TTF_RenderText_Blended_Wrapped(face,value.c_str(),value.size(),theme::White,limit)
        : TTF_RenderText_Blended(face,value.c_str(),value.size(),theme::White);
    if(!surface) return nullptr;
    auto result=renderer_->createText(surface);
    SDL_DestroySurface(surface);
    if(!result.w) return nullptr;
    auto& entry=textTextures_[key];
    entry={result,frame_};
    return &entry.image;
}

Size Renderer::text(const std::string& value,float x,float y,int size,Color c,int wrap,bool bold) {
    if(value.empty()) return {};
    auto* texture=textTexture(value,pixels(size),wrap,bold?Face::Emphasis:Face::Body);
    if(!texture) return {};
    const auto snap=[&](float a){return std::round(a*density_)/density_;};
    Rect rect={snap(x),snap(y+offsetY_),texture->w/density_,texture->h/density_};
    renderer_->text(*texture,c,rect);
    return {int(std::ceil(rect.w)),int(std::ceil(rect.h))};
}

void Renderer::label(const std::string& value,float x,float centerY,float w,int size,Color c,
                     Align align,bool bold,bool shorten) {
    singleLine(value,x,centerY,w,size,c,align,bold?Face::Emphasis:Face::Body,shorten);
}

void Renderer::heading(const std::string& value,float x,float centerY,float w,int size,Color color,Align align) {
    singleLine(value,x,centerY,w,size,color,align,Face::Display,false);
}

void Renderer::singleLine(const std::string& value,float x,float centerY,float w,int size,Color c,
                          Align align,Face role,bool shorten) {
    if(value.empty() || w<1) return;
    int px=pixels(size);
    std::string str=value;
    if(shorten && extent(value,px,0,role).width>w) {
        size_t n=0;
        int available=int((w-extent("…",px,0,role).width-2)*density_);
        if(available>0) TTF_MeasureString(font(px,role),value.c_str(),value.size(),available,nullptr,&n);
        n=std::min(n,value.size());
        while(n>0 && n<value.size() && (value[n]&0xc0)==0x80) --n;
        str=value.substr(0,n)+"…";
    }
    // Avoid trying to put an unbounded company name into a single atlas row.
    if(str.size()*px>gfx::Board::width/2) {
        const auto width=extent(str,px,0,role).width;
        if(width>w) px=std::max(10,int(px*w/width));
    }
    auto* texture=textTexture(str,px,0,role);
    // Rasterize constrained amounts at their final size to keep digits sharp.
    // Preserve the entire value, even in a compact layout or a large-text mode.
    if(texture && texture->w>w*density_+1 && px>10) {
        const int fit=std::max(10,int(px*w*density_/texture->w));
        if(fit<px) texture=textTexture(str,fit,0,role);
    }
    if(!texture) return;
    const float actual=texture->w/density_;
    const float factor=std::min(1.f,w/actual);
    const float tw=actual*factor, th=texture->h/density_*factor;
    if(align==Align::Right) x+=w-tw;
    if(align==Align::Center) x+=(w-tw)/2;
    const auto snap=[&](float a){return std::round(a*density_)/density_;};
    Rect dst={snap(x),snap(centerY+offsetY_-th/2),tw,th};
    renderer_->text(*texture,c,dst);
}

void Renderer::rectangle(float x,float y,float w,float h,Color color) {
    if(w<=0 || h<=0) return;
    renderer_->fill({x,y+offsetY_,w,h},color);
}

void Renderer::gradient(float x,float y,float w,float h,Color a,Color b,bool horizontal) {
    y+=offsetY_;
    SDL_Vertex v[]={{{x,y},tint(a),{}},{{x+w,y},tint(horizontal?b:a),{}},
                    {{x+w,y+h},tint(b),{}},{{x,y+h},tint(horizontal?a:b),{}}};
    int indices[]={0,1,2,0,2,3};
    renderer_->geometry(v,4,indices,6);
}

void Renderer::triangle(Point a,Point b,Point c,Color color) {
    a.y+=offsetY_; b.y+=offsetY_; c.y+=offsetY_;
    SDL_Vertex v[]={{a,tint(color),{}},{b,tint(color),{}},{c,tint(color),{}}};
    renderer_->geometry(v,3,nullptr,0);
}

// A narrow coverage fringe keeps curved edges crisp across fractional DPI scales.
void Renderer::mesh(const std::vector<Point>& p,const std::vector<Point>& n,Color c,float stroke) {
    const int count=int(p.size());
    const float aa=.55f/density_;
    auto& verts=shapeGeometry_.vertices;
    auto& idx=shapeGeometry_.indices;
    verts.clear(); idx.clear();
    verts.reserve(count*4); idx.reserve(count*18);
    auto ring=[&](float delta,Color color) {
        int start=int(verts.size());
        for(int i=0;i<count;++i) {
            verts.push_back({{p[i].x+n[i].x*delta,p[i].y+offsetY_+n[i].y*delta},tint(color),{}});
            if(start) {
                int a=start+i,b=start+(i+1)%count;
                idx.insert(idx.end(),{a-count,b-count,b,a-count,b,a});
            }
        }
    };
    if(stroke>0) {
        float half=stroke/2, inner=std::max(0.f,half-aa);
        ring(-half-aa,alpha(c,0)); ring(-inner,c); ring(inner,c); ring(half+aa,alpha(c,0));
    } else {
        ring(-aa,c);
        for(int i=2;i<count;++i) idx.insert(idx.end(),{0,i-1,i});
        ring(aa,alpha(c,0));
    }
    renderer_->geometry(verts.data(),int(verts.size()),idx.data(),int(idx.size()));
}

void Renderer::round(float x,float y,float w,float h,float r,Color c,float stroke) {
    if(w<=0 || h<=0) return;
    if(r<=0 && !stroke) { rectangle(x,y,w,h,c); return; }
    points_.clear(); normals_.clear();
    corners({x,y,w,h},r,points_,normals_);
    mesh(points_,normals_,c,stroke);
}
void Renderer::dot(float x,float y,float r,Color c,float stroke) {
    round(x-r,y-r,r*2,r*2,r,c,stroke);
}
void Renderer::line(float x,float y,float x2,float y2,Color c,float width) {
    const float dx=x2-x,dy=y2-y,len=std::sqrt(dx*dx+dy*dy);
    if(len<.01f) return;
    const float nx=-dy/len,ny=dx/len;
    const float a=std::max(.01f,width*.5f-.5f/density_),b=width*.5f+.55f/density_;
    SDL_Vertex v[8]{};
    const float distances[]={-b,-a,a,b};
    for(int i=0;i<4;++i) {
        const float ox=nx*distances[i],oy=offsetY_+ny*distances[i];
        const auto col=tint(i==0||i==3?alpha(c,0):c);
        v[i*2]={{x+ox,y+oy},col,{}};
        v[i*2+1]={{x2+ox,y2+oy},col,{}};
    }
    const int idx[]={0,1,2,2,1,3, 2,3,4,4,3,5, 4,5,6,6,5,7};
    renderer_->geometry(v,8,idx,18);
}
void Renderer::shadow(float x,float y,float w,float h,float radius,int strength) {
    for(int k=3;k>=0;--k) {
        const float s=k*2.f;
        round(x-s,y+3-s*.45f,w+s*2,h+s*2,radius+s,alpha(theme::Night,strength/(k+3)));
    }
}

bool Renderer::screenshot(const std::string& path,std::string& error) {
    auto* surface=renderer_->read();
    if (!surface) { error=SDL_GetError(); return false; }
    SDL_IOStream* stream=SDL_IOFromDynamicMem();
    // The default 1 KiB growth quantum can reallocate and copy an entire
    // 4K BMP thousands of times. Estimate the image and header once.
    if(stream) SDL_SetNumberProperty(SDL_GetIOProperties(stream),SDL_PROP_IOSTREAM_DYNAMIC_CHUNKSIZE_NUMBER,
                                     Sint64(surface->w)*surface->h*4+4096);
    bool saved=stream && SDL_SaveBMP_IO(surface,stream,false);
    SDL_DestroySurface(surface);
    if(saved) {
        const auto length=SDL_GetIOSize(stream);
        auto data=static_cast<const char*>(SDL_GetPointerProperty(SDL_GetIOProperties(stream),
                    SDL_PROP_IOSTREAM_DYNAMIC_MEMORY_POINTER,nullptr));
        saved=data && length>0 && storage::writeNewFile(path,std::string(data,static_cast<std::size_t>(length)),error);
    }
    if(!saved && error.empty()) error=SDL_GetError();
    if(stream) SDL_CloseIO(stream);
    return saved;
}
} // namespace gui
