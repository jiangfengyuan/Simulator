#include "desk.hpp"
#include "../drawing.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace gui {
namespace {
using namespace drawing;

float unit(float t) {return std::min(1.f,std::max(0.f,t));}

// Small window onto the player's business. All scenery is generated from
// view state; it never simulates a second economy or advances the clock.
struct Street {
    Drawing& d;
    float w,hour;
    int city,year;
    Pattern rng;
    float night,sunset;
    Paint sky,haze,stone,shadow,lamp;

    Street(Drawing& draw,float width,float time,int location,int date)
        :d(draw),w(width),hour(time),city(location),year(date),rng(5137u+unsigned(city)*239u),
         night(unit((std::abs(time-12.5f)-5.f)*.55f)),
         sunset(unit(1.f-std::abs(std::abs(time-12.5f)-5.25f)*.3f)),
         sky(mix(mix(0x7bc7c4,0xc4b49a,sunset),0x183755,night)),
         haze(mix(mix(0xfaf0bf,0xffbd76,sunset),0x6b6780,night)),
         stone(mix(0x69938b,0x324058,night)),shadow(mix(0x1b5149,0x102637,night)),
         lamp(mix(0xfff3ba,0xffc161,night)) {}

    void atmosphere() {
        d.grad(0,0,w,110,sky,haze);
        d.box(0,109,w,91,haze);
        const float sun=w*.51f+std::sin((hour-12)*.25f)*w*.07f;
        const float y=night>.72f?38:22+sunset*44;
        d.glow(sun,y,91,78,fade(lamp,night>.72f?77:180),fade(lamp,0));
        d.oval(sun,y,night>.72f?11.f:17.f,night>.72f?11.f:17.f,0xfff4ca);
        if(night>.72f) d.oval(sun+4,y-3,10,10,mix(sky,haze,.32f));
        for(int i=0;i<12;++i) {
            const float x=rng.range(0,w),top=rng.range(7,66);
            if(night>.72f) d.oval(x,top,.95f,.95f,fade(lamp,176),6);
            else d.round(x,top,rng.range(13,67),rng.range(.9f,3.4f),2,fade(0xfff6d3,133));
        }
        for(int row=0;row<2;++row) {
            float prev=107;
            for(float x=-18;x<w;x+=18) {
                const float height=75+std::sin(x*.031f+city)*8+row*14+rng.range(-5,5);
                d.quad({x,prev},{x+18,height},{x+18,123},{x,123},
                    mix(haze,stone,row?.6f:.37f),mix(haze,stone,.08f));
                prev=height;
            }
        }
    }

    void landmark() {
        const float x=w*.66f;
        const Paint ink=mix(stone,shadow,.26f);
        if(city==3 && year>=2010) {
            // Twisting lattice over the Pearl River.
            d.stroke(x,14,x,49,1.8f,ink);
            d.box(x-2,29,4,14,ink);
            for(int side:{-1,1}) {
                for(int n=-1;n<=1;++n) {
                    const float a=x+side*(9.f+n*2),b=x+side*(2.f+n*1.1f),c=x+side*(8.f+n*1.6f);
                    d.stroke(a,112,b,70,1.3f,ink);d.stroke(b,70,c,42,1.3f,ink);
                }
            }
            for(int j=0;j<10;++j) {
                const float top=46+j*6.f,r=3+std::abs(top-70)*.18f;
                d.stroke(x-r,top,x+r,top-2,1,ink);
            }
            d.oval(x,43,10,2.4f,ink);d.box(x-5,38,10,4,ink);
            d.oval(x,14,1.3f,1.3f,lamp,8);
        } else if(city==2 && year>=1995) {
            d.stroke(x,12,x,110,2,ink);
            for(int side:{-1,1}) d.stroke(x+side*13,111,x,54,3,ink);
            for(float y:{48.f,81.f}) {
                d.oval(x,y,y<50?7:11,y<50?7:11,ink);
                d.oval(x,y-1,y<50?6:10,2,mix(lamp,ink,.54f));
            }
        } else if(city==5 || (year<1970 && !std::strcmp(world::city(city).iso,"CN"))) {
            d.box(x-5,51,10,59,ink);
            for(int i=0;i<6;++i) {
                const float y=48+i*9.f,r=7+i*1.6f;
                d.box(x-r*.55f,y,r*1.1f,8,ink);
                d.shape({{x-r,y+1},{x,y-5},{x+r,y+1}},shadow);
                d.stroke(x-r-2,y-1,x-r+2,y+1,1.4f,ink);
                d.stroke(x+r+2,y-1,x+r-2,y+1,1.4f,ink);
                d.box(x-1,y+2,2,3,lamp);
            }
            d.stroke(x,33,x,47,1.5f,shadow);
        } else if(year<1970 || city==142) {
            d.box(x-8,59,16,53,ink);
            d.shape({{x-10,60},{x,36},{x+10,60}},shadow);
            d.box(x-11,59,22,4,ink);d.stroke(x,25,x,47,1.3f,ink);
            d.oval(x,72,6,6,lamp);
            d.stroke(x,68,x,72,1.5f,shadow);d.stroke(x,72,x+3,74,1.5f,shadow);
            for(int i=-1;i<=1;++i) d.box(x+i*4-1,82,2,16,shadow);
        } else {
            d.box(x-8,45,16,68,ink);d.box(x-5,37,10,9,ink);d.box(x-1,25,2,15,ink);
            for(int j=0;j<8;++j) d.box(x-7,50+j*7,14,2,fade(lamp,night>.4f?140:75));
        }
    }

    void skyline() {
        for(int row=0;row<2;++row) {
            const float base=110+row*6;
            for(float x=-3;x<w;) {
                const float width=rng.range(8,22);
                const float top=base-rng.range(9,year<1950?23:year<1990?35:55)*(row?.64f:1.f);
                const Paint color=mix(haze,stone,rng.range(.55f,.9f)+row*.08f);
                d.box(x,top,width,base-top,color);
                if(year<1950) d.shape({{x-1,top},{x+width*.52f,top-7},{x+width+1,top}},color);
                else d.box(x+width*.21f,top-3,width*.53f,4,color);
                d.box(x+width*.76f,top,width*.24f,base-top,fade(shadow,68));
                if(row) for(float k=top+4;k<base-3;k+=6)
                    d.box(x+3,k,width*.42f,1.4f,rng.next()<night*.62f?lamp:fade(shadow,93));
                x+=width+rng.range(1,4);
            }
            if(!row) landmark();
        }
    }

    void water() {
        d.grad(0,115,w,85,mix(haze,stone,.83f),shadow);
        for(int i=0;i<80;++i) {
            const float x=rng.range(0,w),y=rng.range(116,190);
            const float length=rng.range(2,23);
            d.box(x,y,length,rng.range(.6f,1.7f),fade(i%2?lamp:shadow,55+int(rng.next()*68)));
        }
        const float ferry=w*.5f+std::sin(hour*.36f)*w*.07f;
        d.oval(ferry,139,29,2,fade(shadow,110));
        d.shape({{ferry-26,131},{ferry+29,131},{ferry+20,138},{ferry-22,138}},shadow);
        d.box(ferry-16,123,33,8,lamp);d.box(ferry-18,121,37,2,shadow);
        for(int i=-2;i<=2;++i) d.box(ferry-2+i*6,124,4,4,shadow);
        d.box(ferry-1,110,1,11,shadow);
        d.shape({{ferry,110},{ferry+10,112},{ferry,115}},0xd65c31);
        d.box(ferry-41,138,19,1,fade(lamp,170));
    }

    // Keep one horizon but distinguish a wharf from an inland high street.
    void boulevard() {
        d.grad(0,115,w,85,mix(stone,shadow,.24f),shadow);
        d.box(0,120,w,3,fade(haze,141));
        for(float x=10;x<w;x+=33) d.box(x,145,17,1,fade(lamp,145));
        for(float x=6;x<w;x+=43) {
            const float top=rng.range(100,109);
            d.box(x,top,2,122-top,shadow);
            d.oval(x+1,top,7,11,mix(stone,shadow,.58f),10);
        }
        const float van=w*.46f+std::sin(hour*.36f)*w*.04f;
        d.oval(van+10,140,27,2,fade(shadow,120));
        d.box(van-14,120,30,17,haze);
        d.shape({{van+16,125},{van+27,125},{van+34,137},{van+16,137}},0xc26839);
        d.box(van+19,127,7,5,shadow);
        d.box(van-14,131,30,4,0xc26839);
        for(float a:{van-6,van+24}) {
            d.oval(a,137,4,4,shadow,12);
            d.oval(a,137,1.5f,1.5f,stone,12);
        }
    }

    void wharf(float l,Paint wall,Paint trim,bool open) {
        const Paint girder=mix(0xca752f,0x9a4c2d,night);
        for(int i:{-1,1}) {
            d.stroke(l+41+i*16,142,l+41+i*6,71,6,girder);
            d.stroke(l+41+i*6,71,l+41,42,2,shadow);
        }
        d.stroke(l+41,42,l-30,72,1.6f,shadow);d.stroke(l+41,42,l+77,72,1.6f,shadow);
        d.box(l-32,70,112,6,girder);d.box(l-32,70,112,1.6f,wall);
        d.box(l+26,59,26,10,wall);d.box(l+29,61,18,6,shadow);
        d.box(l-15,76,1.5f,22,shadow);d.box(l-5,76,1.5f,22,shadow);
        d.box(l-19,97,18,3,shadow);
        d.box(l+5,110,84,49,wall);
        d.shape({{l,112},{l+33,92},{l+65,112}},trim);
        d.shape({{l+33,92},{l+74,92},{w,111},{l+65,112}},shadow);
        d.box(l+5,116,55,7,shadow);
        for(int i=0;i<5;++i) d.box(l+9+i*10,117,6,4,lamp);
        d.box(l+10,128,45,31,shadow);
        for(int i=0;i<(open?2:9);++i) d.box(l+11,128+i*3,43,2.5f,stone);
        d.box(l+64,112,28,47,mix(wall,trim,.64f));
        for(int i:{0,1}) {
            const float y=149-i*15.f;
            d.box(l+43,y,42,14,i?trim:stone);
            for(int j=0;j<8;++j) d.box(l+45+j*5,y+1,1,12,fade(lamp,115));
        }
    }

    void teahouse(float l,Paint wall,Paint trim,bool open) {
        d.box(l+9,94,74,70,wall);
        for(int floor=0;floor<2;++floor) {
            const float y=94+floor*31.f;
            for(int i=0;i<4;++i) {
                const float x=l+14+i*17;
                d.box(x,y+3,14,22,shadow);
                d.box(x+2,y+5,10,17,open?lamp:stone);
                d.box(x+6,y+5,1.5f,17,trim);
                d.box(x+2,y+13,10,1.5f,trim);
                if(floor) d.box(x,y+23,14,13,trim);
            }
            d.shape({{l,y},{l+27,y-18},{l+64,y-18},{l+91,y}},shadow);
            for(int i=0;i<=10;++i) d.stroke(l+7+i*8,y,l+28+i*3.5f,y-18,.8f,stone);
            d.box(l,y,91,3,trim);d.box(l+24,y-20,44,3,shadow);
            d.stroke(l-5,y-5,l+5,y+1,3,shadow);d.stroke(l+86,y+1,w,y-6,3,shadow);
        }
        d.box(l+37,131,18,33,shadow);
        for(int i:{0,1}) {
            const float x=l+9+72*i;
            d.box(x-1,126,2,6,trim);
            d.oval(x,136,5,7,0xd84b25,12);
            d.box(x-1,141,2,6,lamp);
            if(open || night>.25f) d.glow(x,136,10,10,fade(lamp,175),fade(lamp,0));
        }
    }

    void business(int kind,int stock,bool open) {
        const bool yard=kind==world::Factory ||
                        kind==world::Mine || kind==world::Power || kind==world::Water || kind==world::Build;
        const bool shop=kind==world::Retail || kind==world::Food || kind==world::Repair || kind==world::Hotel;
        const float l=w-94;
        const Paint wall=mix(0xfad6a0,0x8f7364,night),trim=mix(0x9e4934,0x753331,night);
        const Paint glass=open?mix(0x306b62,0xfda658,night):shadow;
        d.shape({{l-100,170},{w,151},{w,200},{l-100,200}},shadow);
        d.shape({{l-100,168},{w,149},{w,175},{l-100,186}},mix(0xdcb581,stone,night));
        d.stroke(l-89,185,w,175,2,lamp);
        if(kind==world::Wholesale || kind==world::Freight) wharf(l,wall,trim,open);
        else if(shop && year<1950 && !std::strcmp(world::city(city).iso,"CN")) teahouse(l,wall,trim,open);
        else if(yard) {
            d.box(l+40,54,9,67,trim);
            for(int i=0;i<3;++i) d.box(l+40,56+i*12,9,5,wall);
            d.box(l+38,52,13,4,shadow);
            d.box(l,109,91,56,wall);
            for(int i=0;i<3;++i) {
                const float x=l+i*30;
                d.shape({{x,111},{x+30,87},{x+30,111}},wall);
                d.stroke(x-2,111,x+31,86,4,trim);
                d.box(x+4,115,24,12,glass);
                for(int j=1;j<4;++j) d.box(x+4+j*6,115,1,12,wall);
                d.box(x+5,133,21,32,shadow);
                for(int j=0;j<(open?2:8);++j) d.box(x+6,134+j*4,19,3,stone);
            }
        } else if(shop) {
            // A corner shophouse. Recessed windows and a striped fabric
            // awning keep the silhouette legible at the smallest UI size.
            d.box(l+8,80,68,83,wall);
            d.shape({{l+76,80},{w,89},{w,159},{l+76,163}},mix(trim,wall,.34f));
            d.box(l+4,76,76,6,trim);d.box(l+2,74,80,3,wall);
            d.box(l+11,68,62,6,wall);d.box(l+14,69,56,2,trim);
            for(int i=0;i<4;++i) {
                const float x=l+14+i*15;
                d.box(x,89,10,18,shadow);d.box(x+1,90,8,14,i%2?glass:stone);
                d.box(x+4,89,1,17,wall);d.box(x,96,10,1,wall);
                d.box(x-2,106,14,2,trim);
            }
            d.box(l+6,110,73,6,shadow);
            d.box(l+14,129,31,34,glass);d.box(l+50,129,19,34,shadow);
            if(open) d.box(l+52,135,15,28,night>.25f?lamp:stone);
            else for(int i=0;i<6;++i) d.box(l+14,135+i*4,55,3,stone);
            for(int i=0;i<3;++i) d.box(l+14+10*i,130,1.7f,32,wall);
            d.box(l+11,155,35,8,trim);
            for(int i=0;i<10;++i) {
                const float x=l+6+i*7.3f;
                const Paint color=i%2?0xffedbb:0xcf5b38;
                d.shape({{x,116},{x+7.5f,116},{x+1.5f,129},{x-6,129}},color);
                d.round(x-6,127,7.4f,7,3,mix(color,shadow,.14f));
            }
            d.box(l+77,96,12,34,shadow);d.box(l+81,101,5,22,lamp);
        } else if(kind==world::Farm) {
            d.box(l+3,117,71,44,wall);
            d.shape({{l-5,118},{l+39,87},{l+80,118}},trim);
            d.box(l+23,130,28,31,shadow);
            for(int i=0;i<6;++i) {
                const float x=l-21+i*18;
                d.stroke(x,170,x-16,194,7,i%2?0xc9b357:0x80a049);
            }
        } else {
            const bool finance=world::financial(kind);
            const int floors=year<1950?2:4;
            const float roof=132-15.f*floors;
            d.box(l,roof,81,163-roof,wall);
            d.box(l-2,roof-4,85,6,shadow);
            for(int i=0;i<floors;++i) for(int j=0;j<5;++j) {
                const float x=l+5+15*j,y=roof+5+i*15;
                d.box(x,y,11,10,(j+2*i)%3?glass:stone);
                d.box(x+5,y,1,10,wall);
            }
            d.box(l+4,133,73,30,shadow);
            for(int i=0;i<5;++i) d.box(l+6+i*16,133,5,30,wall);
            if(finance) d.shape({{l-3,roof-4},{l+40,roof-26},{l+84,roof-4}},wall);
        }
        // Boxes appear only when merchandise is actually present.
        for(int i=0;i<std::min(stock,3);++i) {
            const float x=l-12+(i==2?7.f:i*15.f),y=i==2?144:156;
            d.box(x,y,14,12,0xa6582e);d.box(x+1,y+1,12,10,theme::Gold);
            d.stroke(x+1,y+10,x+12,y+1,1.5f,trim);
        }
        const float p=l-30;
        d.box(p,119,3,56,shadow);d.box(p-2,168,7,7,shadow);
        d.box(p-4,115,11,13,shadow);d.box(p-2,117,7,9,lamp);
        d.shape({{p-7,115},{p+1,107},{p+10,115}},shadow);
        if(night>.15f) d.glow(p,121,24,24,fade(lamp,192),fade(lamp,0));
        for(int i=0;i<6;++i) {
            const float x=w-i*9.f,y=174+rng.range(-4,4);
            d.oval(x,y,11,9,mix(shadow,0x769941,rng.next()*.8f),12);
        }
    }
};
} // namespace

void WorldDesk::cityscape(Rect area,int city,int year,int kind,float hour,int stock,bool open,Color backing) {
    area.y+=r().offsetY();
    if(area.y+area.h<=0 || area.y>=a.H()) return;
    const float width=200*area.w/area.h;
    Drawing draw(a.surface_.get(),cityInk,area,width,200,3300);
    Street street(draw,width,hour,city,year);
    street.atmosphere();street.skyline();
    const auto traits=world::city(city).traits;
    if(city==2 || city==3 || city==5 || city==28 || std::strstr(traits,"港口") ||
       std::strstr(traits,"航运")) street.water();
    else street.boulevard();
    street.business(kind,stock,open);
    const Paint paper=backing,clear=fade(paper,0);
    draw.box(-3,-1,width*.25f+3,202,paper);
    draw.grad(width*.25f,-1,width*.26f,202,paper,clear,true);
    draw.grad(0,161,width,39,clear,paper);
    draw.grad(0,0,width,22,paper,clear);
    draw.grad(width-19,0,19,200,clear,paper,true);
}
} // namespace gui
