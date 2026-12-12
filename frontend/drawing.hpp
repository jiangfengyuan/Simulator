#pragma once
#include "renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace gui {
namespace drawing {
constexpr float pi=3.14159265359f;

// Scene colours are specified in 0xRRGGBB. Positions stay in drawing units
// until the last step, including for objects resting on the slanted desktop.
struct Paint {
    SDL_FColor c;
    Paint(unsigned rgb,int a=255):c{((rgb>>16)&255)/255.f,((rgb>>8)&255)/255.f,(rgb&255)/255.f,a/255.f} {}
    Paint(Color p):c{p.r/255.f,p.g/255.f,p.b/255.f,p.a/255.f} {}
    Paint(SDL_FColor p):c(p) {}
};
inline Paint fade(Paint p,int a) { p.c.a=std::max(0,std::min(255,a))/255.f; return p; }
inline Paint mix(Paint a,Paint b,float t) {
    return SDL_FColor{a.c.r+(b.c.r-a.c.r)*t,a.c.g+(b.c.g-a.c.g)*t,
                      a.c.b+(b.c.b-a.c.b)*t,a.c.a+(b.c.a-a.c.a)*t};
}

// Local decoration sequence. Never use the simulation's random state or real
// time here. A paused view and both sides of a view switch must remain stable.
struct Pattern {
    std::uint32_t seed;
    explicit Pattern(std::uint32_t n):seed(n) {}
    float next() { seed=seed*1664525u+1013904223u; return (seed>>8)/16777216.f; }
    float range(float lo,float hi) { return lo+(hi-lo)*next(); }
};

struct Surface {
    Point o{0,0},dx{1,0},dy{0,1};
    Point map(float x,float y) const { return {o.x+x*dx.x+y*dy.x,o.y+x*dx.y+y*dy.y}; }
};

// Supersample *only* the visible scene. The map never keeps a bitmap of the
// world or allocates a larger framebuffer when the player zooms. Text and
// interactive HUD elements are drawn directly at the display's pixel density.
class ScenePass {
    SDL_Renderer* renderer;
    SDL_Texture* active=nullptr;
    Rect visible;
public:
    ScenePass(gfx::Canvas* canvas,SDL_Texture*& buffer,Rect& scene,float density):renderer(canvas->sdl()),visible(scene) {
        auto* r=renderer;
        if(!r) return;
        if(SDL_GetRenderTarget(r)) return;
        if(SDL_RenderClipEnabled(r)) {
            SDL_Rect c{};
            SDL_GetRenderClipRect(r,&c);
            const Rect limit={float(c.x),float(c.y),float(c.w),float(c.h)};
            if(!SDL_GetRectIntersectionFloat(&scene,&limit,&visible)) return;
        }
        if(visible.w<=0 || visible.h<=0) return;
        float scale=std::min({density*2,4096.f/visible.w,2304.f/visible.h});
        if(scale<density*1.1f) return;
        int w=int(std::ceil(visible.w*scale)),h=int(std::ceil(visible.h*scale));
        if(buffer && (buffer->w!=w || buffer->h!=h)) {
            SDL_DestroyTexture(buffer);
            buffer=nullptr;
        }
        if(!buffer) {
            buffer=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,w,h);
            if(!buffer) return; // low-memory drivers can draw directly
            SDL_SetTextureScaleMode(buffer,SDL_SCALEMODE_LINEAR);
            SDL_SetTextureBlendMode(buffer,SDL_BLENDMODE_NONE);
        }
        if(!SDL_SetRenderTarget(r,buffer)) return;
        active=buffer;
        SDL_SetRenderDrawColor(r,19,54,66,255);
        SDL_RenderClear(r);
        const float sx=w/visible.w,sy=h/visible.h;
        scene={(scene.x-visible.x)*sx,(scene.y-visible.y)*sy,scene.w*sx,scene.h*sy};
    }
    ScenePass(const ScenePass&)=delete;
    ScenePass& operator=(const ScenePass&)=delete;
    ~ScenePass() {
        if(!active) return;
        SDL_SetRenderTarget(renderer,nullptr);
        SDL_RenderTexture(renderer,active,nullptr,&visible);
    }
};

// Batches the scene as plain, untextured triangles. Clip and restore the
// previous scrolling viewport even when an illustration extends off screen.
class Drawing {
    gfx::Canvas* renderer;
    // Drawings are submitted sequentially. Retain capacity between frame batches.
    std::vector<SDL_Vertex>& vertices;
    std::vector<int>& indices;
    SDL_Rect oldClip{};
    bool clipped;
    float sx,sy,x0,y0;
    int next() const { return int(vertices.size()); }
    void add(Point p,Paint c) {
        const auto q=surface.map(p.x,p.y);
        vertices.push_back({{x0+q.x*sx,y0+q.y*sy},c.c,{0,0}});
    }
    void fan(int start,int n) {
        for(int i=2;i<n;++i) indices.insert(indices.end(),{start,start+i-1,start+i});
    }
public:
    Surface surface;
    Rect extent{};
    Drawing(gfx::Canvas* r,GeometryBuffer& buffer,Rect a,float width=1280,float height=720,int reserve=1024,Rect viewport={})
        :renderer(r),vertices(buffer.vertices),indices(buffer.indices),
         clipped(r->clipped()),sx(a.w/width),sy(a.h/height),x0(a.x),y0(a.y) {
        vertices.clear();
        indices.clear();
        vertices.reserve(reserve);
        indices.reserve(reserve*2);
        oldClip=r->clip();
        if(viewport.w<=0 || viewport.h<=0) viewport=a;
        extent={(viewport.x-a.x)/sx,(viewport.y-a.y)/sy,viewport.w/sx,viewport.h/sy};
        SDL_Rect bounds{int(std::floor(viewport.x)),int(std::floor(viewport.y)),int(std::ceil(viewport.w)),int(std::ceil(viewport.h))};
        if(clipped) {
            SDL_Rect both{};
            if(!SDL_GetRectIntersection(&oldClip,&bounds,&both)) both={0,0,0,0};
            bounds=both;
        }
        r->clip(&bounds);
    }
    Drawing(const Drawing&)=delete;
    Drawing& operator=(const Drawing&)=delete;
    ~Drawing() {
        if(!indices.empty())
            renderer->geometry(vertices.data(),int(vertices.size()),indices.data(),int(indices.size()));
        renderer->clip(clipped?&oldClip:nullptr);
    }
    void shape(std::initializer_list<Point> pts,Paint color) {
        const int i=next();
        for(auto p:pts) add(p,color);
        fan(i,int(pts.size()));
    }
    void quad(Point a,Point b,Point c,Point d,Paint top,Paint bottom) {
        const int i=next();
        add(a,top);add(b,top);add(c,bottom);add(d,bottom);
        fan(i,4);
    }
    void grad(float x,float y,float w,float h,Paint a,Paint b,bool horizontal=false) {
        if(horizontal) quad({x,y+h},{x,y},{x+w,y},{x+w,y+h},a,b);
        else quad({x,y},{x+w,y},{x+w,y+h},{x,y+h},a,b);
    }
    void box(float x,float y,float w,float h,Paint color) { grad(x,y,w,h,color,color); }
    // Extend the scene into spare screen area without cropping landmarks or
    // stretching the projection. The central gradient stays fixed in world space.
    void background(Paint top,Paint bottom) {
        const float x=extent.x-2,w=extent.w+4;
        if(extent.y<0) box(x,extent.y-2,w,2-extent.y,top);
        grad(x,0,w,620,top,bottom);
        if(extent.y+extent.h>620) box(x,620,w,extent.y+extent.h-618,bottom);
    }
    void stroke(float x,float y,float xx,float yy,float w,Paint color) {
        float len=std::hypot(xx-x,yy-y);
        if(len<.001f) return;
        float dx=(y-yy)*w/(2*len),dy=(xx-x)*w/(2*len);
        shape({{x+dx,y+dy},{xx+dx,yy+dy},{xx-dx,yy-dy},{x-dx,y-dy}},color);
    }
    void arc(float x,float y,float rx,float ry,float from,float to,float w,Paint color,int n=20) {
        Point last{x+std::cos(from)*rx,y+std::sin(from)*ry};
        for(int i=1;i<=n;++i) {
            float t=from+(to-from)*i/n;
            Point p{x+std::cos(t)*rx,y+std::sin(t)*ry};
            stroke(last.x,last.y,p.x,p.y,w,color);
            last=p;
        }
    }
    void glow(float x,float y,float rx,float ry,Paint inner,Paint outer,int n=40) {
        const int i=next();
        add({x,y},inner);
        for(int j=0;j<=n;++j) {
            float t=2*pi*j/n;
            add({x+std::cos(t)*rx,y+std::sin(t)*ry},outer);
        }
        fan(i,n+2);
    }
    void oval(float x,float y,float rx,float ry,Paint color,int n=24) { glow(x,y,rx,ry,color,color,n); }
    void round(float x,float y,float w,float h,float r,Paint color) {
        const int i=next();
        r=std::max(0.f,std::min({r,w*.5f,h*.5f}));
        for(int k=0;k<4;++k) {
            float cx=x+((k==0 || k==3)?r:w-r),cy=y+(k<2?r:h-r);
            for(int j=0;j<=5;++j) {
                float t=pi*(1+.5f*k+j*.1f);
                add({cx+std::cos(t)*r,cy+std::sin(t)*r},color);
            }
        }
        fan(i,24);
    }
};
} // namespace drawing
} // namespace gui
