#include "drawing.hpp"

namespace gui {
using namespace drawing;
namespace {
const unsigned colors[]={
    0x23674e,0x685b60,0x315374,0x915533,0x167661,0x965239,0x704953,0x176357,
    0x225875,0x923b33,0x645679,0x1f526c,0x494c81,0x23675f,0x35586e,0x7d5933,
    0x395493,0x98455c,0x34716a,0x985049,0x69518e,0x1a6555,0x214454,0x854f2f
};

void box(Drawing& d,float x,float y,float w,float h,Paint face) {
    d.box(x,y,w,h,face);
    d.box(x+w*.39f,y,w*.19f,h*.43f,0xffdea0);
    d.box(x+w*.66f,y+h*.72f,w*.21f,h*.15f,0xffedc4);
    d.box(x+w-2,y,2,h,fade(0x753a22,126));
    d.box(x,y,w,2,0xffcc7a);
}

// Individual silhouettes use a common 64-unit grid. No font glyphs or
// textures are used for the business marks, even in the compact picker.
void mark(Drawing& d,int id) {
    const Paint white=0xfff2d5,gold=0xffc05f,c=colors[id];
    switch(id) {
    case 0: // grain
        d.stroke(31,52,31,20,4,white);
        for(int i=0;i<3;++i) {
            float y=13+i*10.f;
            d.shape({{12,y},{24,y+3},{31,y+12},{19,y+10}},gold);
            d.shape({{50,y},{38,y+3},{31,y+12},{43,y+10}},white);
        }
        d.shape({{31,6},{37,13},{31,22},{25,13}},gold);break;
    case 1: // ore
        d.shape({{7,43},{22,15},{36,43}},white);
        d.shape({{22,43},{39,10},{57,43}},gold);
        d.shape({{39,10},{57,43},{40,35}},white);
        d.box(8,47,48,4,white);break;
    case 2: // factory
        d.box(10,31,44,19,white);
        d.box(12,13,8,24,gold);
        for(int i=0;i<2;++i) d.shape({{18+i*17.f,32},{35+i*17.f,20},{35+i*17.f,33}},white);
        for(int i=0;i<4;++i) d.box(15+i*10.f,37,5,6,c);
        break;
    case 3:
        d.shape({{32,9},{46,9},{31,31},{16,31}},white);
        d.shape({{16,29},{49,26},{23,56},{30,36}},gold);break;
    case 4: // water and leaf
        d.shape({{32,8},{47,30},{17,30}},white);
        d.oval(32,34,16,17,white);
        d.shape({{22,42},{32,25},{52,19},{44,37}},gold);
        d.stroke(20,46,42,28,3,c);break;
    case 5:
        d.box(17,11,6,41,white);d.box(9,16,47,5,gold);d.box(7,47,27,5,white);
        d.stroke(20,9,45,18,3,white);d.box(43,20,3,14,white);
        d.box(37,34,15,10,gold);break;
    case 6: box(d,9,33,22,18,0xe28840);box(d,33,33,22,18,0xe28840);box(d,21,13,22,18,0xe28840);break;
    case 7: // awning
        d.box(13,25,38,25,white);d.box(18,33,12,17,c);d.box(34,33,12,9,c);
        d.shape({{14,13},{50,13},{56,25},{8,25}},gold);
        for(int i=0;i<5;++i) d.oval(13+i*9.5f,25,5,6,i%2?white:gold,14);
        break;
    case 8:
        d.round(7,16,29,26,3,white);d.round(39,24,16,18,3,gold);
        d.box(42,27,9,7,c);
        for(float x:{18.f,46.f}) {d.oval(x,44,7,7,c);d.oval(x,44,5,5,white);} break;
    case 9:
        d.box(9,42,46,5,white);d.oval(32,35,19,15,gold);
        d.box(9,36,46,4,c);d.box(30,13,4,10,white);d.oval(32,14,5,3,white);break;
    case 10:
        d.box(15,10,34,44,white);d.box(28,40,8,14,c);
        for(int i=0;i<3;++i) for(int j=0;j<3;++j) d.box(20+i*9.f,15+j*8.f,5,5,c);
        d.box(9,35,46,4,gold);break;
    case 11:
        d.round(9,12,46,34,4,white);d.box(13,16,38,25,c);d.box(6,48,52,4,gold);
        d.stroke(25,22,18,29,3,white);d.stroke(18,28,25,35,3,white);
        d.stroke(39,22,46,29,3,white);d.stroke(46,28,39,35,3,white);
        d.stroke(35,19,29,38,3,gold);break;
    case 12:
        for(int i=0;i<3;++i) d.arc(32,46,16+i*8.f,16+i*8.f,-2.39f,-.75f,5,i==2?gold:white);
        d.oval(32,45,6,6,gold);break;
    case 13:
        d.shape({{7,23},{32,9},{57,23}},gold);d.box(9,46,46,6,white);
        for(int i=0;i<4;++i) d.box(14+i*10.f,26,6,18,white);
        break;
    case 14:
        d.shape({{8,31},{32,9},{56,31}},gold);d.box(15,28,34,23,white);d.box(27,35,10,16,c);break;
    case 15:
        d.oval(21,27,13,13,gold);d.oval(21,27,6,6,c);
        d.box(31,24,23,7,white);d.box(47,29,6,11,white);d.box(37,30,5,6,white);break;
    case 16:
        d.box(25,12,14,22,white);d.box(21,10,22,5,white);
        d.shape({{25,27},{39,27},{53,51},{11,51}},white);
        d.shape({{24,36},{40,36},{46,47},{18,47}},gold);
        d.oval(45,17,4,4,gold);break;
    case 17:
        d.oval(32,22,11,11,white);d.oval(32,47,20,12,gold);d.box(9,50,46,10,c);break;
    case 18:
        d.shape({{8,25},{32,12},{56,25},{32,37}},white);
        d.shape({{17,34},{32,41},{47,34},{47,45},{32,52},{17,45}},gold);
        d.box(51,24,3,18,white);break;
    case 19:
        d.round(12,18,40,32,5,white);d.round(22,11,20,12,3,white);d.box(26,15,12,5,c);
        d.box(28,24,8,20,c);d.box(22,30,20,8,c);break;
    case 20:
        d.round(9,24,33,24,4,white);d.shape({{40,33},{55,25},{55,49},{40,40}},gold);
        d.oval(18,16,7,7,gold);d.oval(34,15,8,8,gold);break;
    case 21:
        d.oval(32,32,22,22,gold);d.arc(7,32,19,22,-1.15f,1.15f,3,c);
        d.arc(57,32,19,22,2,4.28f,3,c);d.stroke(32,10,32,54,3,c);d.stroke(10,32,54,32,3,c);break;
    case 22:
        d.round(12,13,39,39,4,white); for(int i=0;i<3;++i) d.box(20+9.f*i,35-6.f*i,6,11+6.f*i,c);
        break;
    default:
        d.arc(18,23,10,10,1,5,4,gold);d.arc(46,23,10,10,-2,2,4,gold);
        d.box(19,11,26,16,gold);d.oval(32,27,13,11,gold);d.box(29,33,6,15,white);d.box(20,46,24,5,white);
    }
}

void warehouse(Drawing& d) {
    for(float x:{-18.f,166.f,354.f}) {
        d.box(x,11,154,128,0x325660);
        for(int j=0;j<3;++j) {
            float y=12+j*41.f;
            for(int a=0;a<3;++a) {
                float h=22.f+(a+j)%3*6;
                box(d,x+9+44.f*a,y+36-h,41,h,(a+j)%3?0xda8946:0xb76439);
            }
            d.box(x,y+36,146,6,0xe8b067);
            d.box(x,y+42,146,3,0x254958);
        }
        d.box(x,8,7,142,0x497881);d.box(x+145,8,7,142,0x497881);
    }
    d.shape({{334,0},{392,0},{471,140},{430,140}},fade(0xffedbb,60));
    d.box(0,162,294,14,0x704234); d.box(0,167,292,6,0xe3a45f);
    d.box(42,175,12,29,0x343339);d.box(265,175,12,29,0x343339);
    box(d,28,94,77,68,0xdb844e);box(d,108,119,57,43,0xeaa363);
    d.box(177,120,75,41,0x204452);d.round(181,123,67,36,3,0x4b838e);
    d.box(188,130,38,4,0xffedb6);d.box(188,140,54,2,0xffedb6);d.box(188,149,33,2,0xffc459);
    d.round(172,159,85,5,2,0x718483);
    d.box(314,171,158,8,0x28434b);
    for(float x:{333.f,451.f}) d.oval(x,183,9,9,0x173241);
    box(d,320,118,71,53,0xe0a15a);box(d,394,118,71,53,0xdb8440);box(d,357,83,59,35,0xe69c45);
}

void factory(Drawing& d) {
    d.grad(0,0,480,148,0x213d4d,0x659a9b);
    for(int i=0;i<8;++i) {
        float x=i*64.f;
        d.box(x,22,58,52,0xffcf81);
        d.box(x+28,22,3,52,0x8e8060);
        d.box(x,48,58,3,0xa67752);
        d.stroke(x,10,x+58,75,4,0x33555a);
    }
    d.box(0,76,480,7,0x234550);
    d.box(0,6,480,8,0xf0a04d);
    for(float x:{12.f,307.f}) {
        d.round(x,56,160,106,5,0x153948);
        d.round(x+6,61,112,96,4,0x497887);
        d.box(x+21,77,82,52,0x1b414f);
        d.box(x+45,89,47,23,0x316471);
        d.box(x+20,140,80,7,0xa1baa7);
        d.box(x+126,68,25,29,0x75bfab);
        for(int j=0;j<3;++j) d.oval(x+139,108+17.f*j,5,5,j?0xe4ba6f:0xf2714a);
    }
    d.box(39,146,315,29,0x193741);
    for(int i=0;i<15;++i) d.oval(51+i*21.f,160,8,8,0x829695);
    d.stroke(320,138,277,65,28,0xbb632b);d.stroke(320,134,277,61,21,0xffb341);
    d.stroke(277,65,214,92,25,0xe58c37);d.stroke(277,61,214,89,13,0xffca5e);
    static constexpr Point joints[]={{320,132},{277,65},{214,92}};
    for(auto p:joints) {
        d.oval(p.x,p.y,17,17,0x432e2e);d.oval(p.x,p.y,12,12,0xffab41);d.oval(p.x,p.y,7,7,0x24404c);
    }
    d.box(210,99,8,22,0x203945);d.box(199,110,30,6,0x203945);
    for(float x:{81.f,133.f,194.f,375.f}) box(d,x,119,39,27,0xc87f43);
    d.box(0,173,480,8,0x223746);
    for(int i=0;i<18;++i) d.stroke(7+i*28.f,180,17+i*28.f,173,7,0xffbb4b);
}

void software(Drawing& d) {
    d.box(0,0,480,154,0xb5cbbc);
    for(int i=0;i<5;++i) {
        float x=i*47.f;
        d.grad(x,0,43,107,0x69b6cf,0xffe19f);
        d.box(x,54.f+(i*13)%40,26,45,0x74a7ac);
        d.box(x+29,47.f+(i*17)%45,14,60,0x407788);
    }
    d.round(260,15,201,84,4,0x386169);d.round(264,19,193,76,3,0xffebc0);
    for(int i=0;i<4;++i) {
        float x=271+45.f*i;
        d.box(x,27,37,4,0xaa8d67);
        d.box(x,36,37,19,i%2?0xf59e56:0x83c6ae);
        if(i!=1) d.box(x,59,37,21,i%2?0x427695:0xf1c967);
    }
    d.box(0,138,480,10,0xac6342);
    d.box(0,134,480,7,0xe8aa65);
    for(float x:{30.f,190.f,344.f}) {
        d.box(x+47,109,7,24,0x234151);d.box(x+25,131,51,3,0x234151);
        d.round(x,63,102,62,4,0x16374a);d.box(x+5,68,92,50,0x24566a);
        for(int j=0;j<6;++j) {
            d.box(x+10,74+j*7.f,4,3,0x619392);
            d.box(x+19+(j%2)*9,74.f+j*7.f,21.f+(j*13)%43,3,j%2?0xffbf67:0x89dec6);
        }
        d.round(x+65,141,65,55,12,0x254557);d.round(x+70,146,54,34,10,0x417582);
    }
    d.box(137,110,24,24,0xd46341);d.oval(149,110,12,3,0xf8c979);
}

void district(Drawing& d,int id) {
    Pattern rng(72+id);
    Paint main=colors[id],mist=mix(main,0xffce86,.53f);
    d.grad(0,0,480,200,mist,0xffd69b);
    d.oval(377,55,31,31,0xffedc0);
    d.box(328,63,123,3,0xffdda5);
    if(id==0 || id==1 || id==3 || id==4) {
        for(int i=0;i<11;++i) {
            float x=i*48.f,y=rng.range(40,93);
            d.shape({{x-82,145},{x,y},{x+55,145}},mix(main,mist,.59f));
            d.shape({{x-82,145},{x,y},{x-8,145}},mix(main,mist,.78f));
        }
        for(int i=0;i<4;++i) {
            float x=277+i*51.f,y=59.f+i%2*31;
            d.stroke(x,y,x,166,4,0xffedc0);
            for(int j=0;j<3;++j) {
                float a=2*pi*j/3;
                d.shape({{x,y},{x+34*std::cos(a),y+34*std::sin(a)},{x+9*std::cos(a+.6f),y+9*std::sin(a+.6f)}},0xfff0c5);
            }
        }
        d.oval(400,179,296,46,mix(main,mist,.27f));
        d.oval(111,200,320,61,main);
    } else {
        for(float x=-14;x<480;) {
            float w=rng.range(24,64),y=rng.range(26,125);
            Paint c=mix(main,mist,rng.range(.1f,.75f));
            d.box(x,y,w,166-y,c);
            d.box(x,y,w*.34f,166-y,mix(c,0xffc17a,.51f));
            for(float v=y+6;v<153;v+=9) d.box(x+w*.39f,v,w*.54f,3,fade(0xffdea0,144));
            x+=w+4;
        }
        d.box(0,145,480,8,main);
        d.grad(0,153,480,47,0xf6c785,main);
        for(int i=0;i<48;++i)
            d.box(rng.range(5,476),rng.range(153,199),rng.range(7,42),2,fade(0xffde9d,91));
    }
    d.oval(116,101,66,66,fade(0xffebbb,166));
    d.oval(116,101,61,61,main);
    d.surface={{66,51},{1.56f,0},{0,1.56f}};
    mark(d,id);
    d.surface={};
}
} // namespace

void Renderer::sectorArt(int id,Rect target,float radius) {
    if(id<0 || id>23 || target.h<1 || target.w<1) return;
    if(target.w<=target.h*1.25f) {
        unsigned c=colors[id];
        round(target.x,target.y,target.w,target.h,radius,
            rgb(Uint8(c>>16),Uint8(c>>8),Uint8(c)));
        target.y+=offsetY_;
        Drawing d(renderer_,sceneGeometry_,target,64,64,360);
        mark(d,id);
        return;
    }
    target.y+=offsetY_;
    Drawing d(renderer_,sceneGeometry_,target,480,200,2500);
    d.grad(0,0,480,200,0x355866,0xd5c08c);
    d.grad(0,139,480,61,0xa48968,0xeec991);
    if(id==7 || id==6 || id==8) warehouse(d);
    else if(id==2 || id==5) factory(d);
    else if(id==11 || id==16) software(d);
    else district(d,id);
    d.grad(0,165,480,35,fade(0x102c3d,0),fade(0x102c3d,88));
}
} // namespace gui
