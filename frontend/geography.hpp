#pragma once
#include "places.hpp"
#include <SDL3/SDL.h>

namespace gui { namespace iso {
using Point=SDL_FPoint;
constexpr float slope=.482f;
struct Lot {float u,v,w,h;};
struct XYZ {float u,v,z;};

struct Viewport {
    float x=640,y=338,k=1;
    Point p(float u,float v,float z=0) const {return {x+(u-v)*k,y+((u+v)*slope-z)*k};}
};

constexpr Lot campusLots[]={{-158,-155,119,114},{-201,82,145,96},{63,-204,128,142},{74,78,105,104}};
constexpr Point cityCenters[]={{11,11},{11,520},{317,-295},{-295,11},{317,11},{11,-295}};
constexpr Viewport cityCamera{640,326,.76f};
constexpr Viewport floorCamera{640,355,1.08f};
constexpr Viewport deskCamera{640,310,2.35f};
constexpr XYZ deskObjects[]={{-72,-34,21},{52,-22,54},{-10,68,9},{122,47,9},{138,-52,23}};
constexpr Viewport roomCamera{640,375,1.59f};
constexpr Point stations[][2]={
        {{-2,5},{45,-39}},{{23,-44},{-25,6}},{{10,3},{-12,-54}},
        {{-27,13},{27,-38}},{{-29,-19},{43,33}},{{-34,0},{39,-3}},
        {{-24,-15},{34,24}},{{-32,-38},{35,14}},{{-12,23},{41,-17}},
        {{-30,-40},{36,0}},{{-31,23},{21,-32}},{{-38,-14},{0,31}}
    };
}} // namespace gui::iso
