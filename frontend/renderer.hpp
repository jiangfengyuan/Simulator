#pragma once
#include "graphics/canvas.hpp"
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>

#include <array>
#include <map>
#include <memory>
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
// Ink, book cloth, warm paper and brass. Use the same language for the HUD,
// the desk and the terminal. The diorama itself retains its own art palette.
constexpr Color Navy=rgb(21,49,48), Night=rgb(14,37,37), Deep=rgb(24,66,61);
constexpr Color Ink=rgb(35,48,45), Muted=rgb(88,98,89), Dim=rgb(196,213,201);
constexpr Color Gold=rgb(244,194,116), Honey=rgb(255,225,169), Brass=rgb(143,82,17);
constexpr Color Mint=rgb(143,226,190), Teal=rgb(19,101,81), Pine=rgb(15,72,60);
constexpr Color White=rgb(255,254,249), Paper=rgb(255,252,241), Linen=rgb(243,239,225);
constexpr Color Line=rgb(212,207,187), Foam=rgb(219,239,227), Cream=rgb(251,230,191);
constexpr Color Warn=rgb(168,57,40), Peach=rgb(255,231,214), Coral=rgb(255,165,139);
constexpr Color Blue=rgb(42,89,116), Mist=rgb(225,236,239);
}

enum class Icon {
    None, Sail, Home, Desk, Screen, Folder, People, Buildings, Report, Lab, Book,
    Plus, Minus, Close, Check, Up, Down, Left, Right, Arrow, Play, Fast, More,
    Wallet, In, Out, Bills, Calendar, Clock, Box, Gear, Sliders, Mail, Pencil,
    Bolt, Link, Coin, Flag, Trophy, Info, Alert, Help, Lock, Save, Sun, Full,
    Refresh, Branch, Globe, Chart, List, Archive, Pin, Briefcase, Balance, Bank,
    Person, Exit, Scale, Hand, Search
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
    // Display faces are reserved for titles. Small controls and amounts stay sans.
    void heading(const std::string& value,float x,float centerY,float w,int size,Color color,
                 Align align=Align::Left);
    Size measureHeading(const std::string& value,int size);
    void harbor(Rect area,float time,bool evening=false);
    void officeScene(Rect area,bool upgraded,float time,const std::vector<float>& balances);
    void landscape(Rect area,Rect viewport,const MapView& map,float time);
    void wordmark(Rect area);
    void sectorArt(int index,Rect target,float radius=0);
    bool screenshot(const std::string& path,std::string& error);
private:
    struct Glyphs { gfx::Image image; Uint64 seen; };
    enum class Face { Body, Emphasis, Display };
    struct CloseFont { void operator()(TTF_Font* f) const { TTF_CloseFont(f); } };
    using Font = std::unique_ptr<TTF_Font,CloseFont>;
    // Destroy the primary face before its CJK fallback. Both belong to the same size.
    struct FontPair { Font extra, han, latin; Uint64 seen=0; };
    int pixels(int size) const;
    TTF_Font* font(int px,Face role);
    Size extent(const std::string& value,int px,int wrap,Face role);
    const gfx::Image* textTexture(const std::string& value,int px,int wrap,Face role);
    void singleLine(const std::string& value,float x,float centerY,float w,int size,Color c,
                    Align align,Face role,bool shorten);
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
    std::array<FontPair,3> base_;
    std::map<std::pair<int,Face>,FontPair> fonts_;
    std::map<std::string,Glyphs> textTextures_;
};
} // namespace gui
