#pragma once
#include "graphics/canvas.hpp"
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace gui {
using Color = SDL_Color;
using Rect = SDL_FRect;
using Point = SDL_FPoint;
constexpr Color rgb(Uint8 r, Uint8 g, Uint8 b, Uint8 a=255) { return {r,g,b,a}; }
inline Color alpha(Color c,int a) { c.a=static_cast<Uint8>(a); return c; }
struct Size { int width=0, height=0; };

namespace theme {
constexpr Color Navy=rgb(53,42,34), Night=rgb(42,33,28), Deep=rgb(73,55,45);
constexpr Color Ink=rgb(41,44,41), Muted=rgb(101,94,81), Dim=rgb(206,193,167);
constexpr Color Gold=rgb(237,190,114), Honey=rgb(253,219,159), Brass=rgb(139,84,23);
constexpr Color Mint=rgb(147,218,186), Teal=rgb(37,91,72), Pine=rgb(23,63,50);
constexpr Color White=rgb(255,254,247), Paper=rgb(253,247,233), Linen=rgb(244,235,221);
constexpr Color Line=rgb(217,203,179), Foam=rgb(222,235,216), Cream=rgb(247,227,190);
constexpr Color Warn=rgb(168,62,49), Peach=rgb(255,227,207), Coral=rgb(255,158,129);
constexpr Color Blue=rgb(48,92,115), Mist=rgb(227,235,235);
}

enum class Icon {
    None, Sail, Home, Desk, Screen, Folder, People, Buildings, Report, Lab, Book,
    Plus, Minus, Close, Check, Up, Down, Left, Right, Arrow, Play, Fast, More,
    Wallet, In, Out, Bills, Calendar, Clock, Box, Gear, Sliders, Mail, Pencil,
    Bolt, Link, Coin, Flag, Trophy, Info, Alert, Help, Lock, Save, Sun, Full,
    Refresh, Branch, Globe, Chart, List, Archive, Pin, Briefcase, Balance, Bank,
    Person, Exit, Scale, Hand
};
enum class Align { Left, Center, Right };

struct GeometryBuffer {
    std::vector<SDL_Vertex> vertices;
    std::vector<int> indices;
};

class Renderer {
public:
    Renderer(gfx::Canvas* renderer,const std::string& assetDirectory,int textScale);
    ~Renderer();
    bool ready() const { return ready_; }
    const std::string& error() const { return error_; }
    void setTextScale(int percent);
    void setDensity(float density);
    void setOffsetY(float offset) { offsetY_ = offset; }
    float offsetY() const { return offsetY_; }
    void beginFrame();
    void resetTextures();
    void clip(Rect rect);
    void clearClip();
    void rectangle(float x,float y,float w,float h,Color color);
    void gradient(float x,float y,float w,float h,Color a,Color b,bool horizontal=false);
    void round(float x,float y,float w,float h,float radius,Color color,float stroke=0);
    void shadow(float x,float y,float w,float h,float radius,int strength=36);
    void line(float x1,float y1,float x2,float y2,Color color,float width=1.5f);
    void dot(float x,float y,float r,Color color,float stroke=0);
    void triangle(Point a,Point b,Point c,Color color);
    void icon(Icon id,float cx,float cy,float diameter,Color color);
    Size measure(const std::string& value,int size,int wrap=0,bool bold=false);
    Size text(const std::string& value,float x,float y,int size,Color color,int wrap=0,bool bold=false);
    // Single line. Shrink amounts to fit and ellipsize long labels only when requested.
    void label(const std::string& value,float x,float centerY,float w,int size,Color color,
               Align align=Align::Left,bool bold=false,bool shorten=false);
    void harbor(Rect area,float time,bool evening=false);
    void officeScene(Rect area,bool upgraded,float time,const std::vector<float>& balances);
    void landscape(Rect area,Rect viewport,const MapView& map,float time);
    void wordmark(Rect area);
    void sectorArt(int index,Rect target,float radius=0);
    bool screenshot(const std::string& path,std::string& error);
private:
    struct Glyphs { gfx::Image image; Uint64 seen; };
    TTF_Font* font(int size,bool bold);
    const gfx::Image* textTexture(const std::string& value,int size,int wrap,bool bold);
    void mesh(const std::vector<Point>& points,const std::vector<Point>& normals,Color color,float stroke);
    gfx::Canvas* renderer_;
    GeometryBuffer sceneGeometry_,shapeGeometry_;
    std::vector<Point> points_,normals_;
    int textScale_;
    float density_=1, offsetY_=0;
    bool ready_=false;
    std::string error_;
    Uint64 frame_=0;
    SDL_Texture* sceneBuffer_=nullptr;
    TTF_Font* base_=nullptr;
    std::map<int,TTF_Font*> fonts_;
    std::map<std::string,Glyphs> textTextures_;
};
} // namespace gui
