#include "isometric.hpp"

namespace gui {
namespace iso {
namespace {

void lane(Iso& i,float u,float v,float length,bool across) {
    auto strip=[&](float t,float offset,float len,float w,Paint c) {
        if(across) i.tile(u+t,v+offset,0,len,w,c);
        else i.tile(u+offset,v+t,0,w,len,c);
    };
    strip(0,-32,length,64,0xd5d8c4);
    strip(0,-25,length,50,road);
    for(float s:{-22.f,21.f}) strip(0,s,length,1.4f,0xe9e0b6);
    for(float k=6;k<length-4;k+=28) strip(k,-.7f,14,1.4f,0xffd47b);
}
void crossing(Iso& i,float u,float v,bool across) {
    for(float j=-18;j<=18;j+=6) {
        if(across) i.tile(u-5,v+j-1,0,10,3.5f,0xfef1c9);
        else i.tile(u+j-1,v-5,0,3.5f,10,0xfef1c9);
    }
}

void cooling(Iso& i,float u,float v,float z) {
    i.shade(u,v,z,26,19,6);
    i.block(u,v,z,26,19,8,0x93aba9);
    i.disc(u+13,v+10,z+8,10,0x305360);
    auto c=i.p(u+13,v+10,z+8);
    for(int j=0;j<6;++j) {
        float a=i.time*1.5f+j*pi/3;
        i.d.shape({c,{c.x+std::cos(a)*8,c.y+std::sin(a)*4},
                   {c.x+std::cos(a+.55f)*8,c.y+std::sin(a+.55f)*4}},0x91b0ad);
    }
}
void mast(Iso& i,float u,float v,float z,Paint flag) {
    i.post(u,v,z,1.6f,41,slate);
    const auto q=i.p(u,v,z+40);
    const float v0=std::cos(i.time*1.35f)*2;
    i.d.shape({q,{q.x+21,q.y+6+v0},{q.x,q.y+13}},flag);
    i.disc(u,v,z+41,3,0xffe392);
}
void arrival(Iso& i,float u,float v,float z,float width) {
    i.block(u-7,v,z,width+14,22,2,0xe1be8b);
    i.block(u-5,v,z+2,width+10,15,2,0xffe9af);
    i.block(u-3,v,z+4,width+6,8,2,0xe6bf83);
    i.prism(u,v-2,z+5,width,4,23,ceramic,ink,slate);
    for(int j=0;j<3;++j) {
        i.front(u+1+j*width/3,v+2,z+6,width/3-2,20,glass);
        i.front(u+1+j*width/3,v+2,z+18,width/3-2,3,sky);
    }
    for(float pos:{1.f,width-1}) i.post(u+pos,v+10,z+2,1.2f,27,slate);
    i.prism(u-4,v-2,z+28,width+8,16,4,0xffcf62,0xd7772b,0x994331);
}

void headquarters(Iso& i,const Lot& t,const MapView& m) {
    const float u=t.u,v=t.v,w=t.w,h=t.h,z=3;
    const int levels=std::min(6,4+(m.sites-1)/2);
    const float top=51+levels*17.f;
    i.shade(u,v,z,w,h,55);
    i.building(u,v,z,w,h,37,0xffddaa,2,9);
    for(int j=0;j<5;++j) {
        i.prism(u+1+j*28.f,v+h,z,4,3,36,ceramic,ceramic,0xbe8c64);
        i.prism(u+w,v+2+j*26.f,z,3,4,36,sand,ceramic,0xcd956c);
    }
    arrival(i,u+39,v+h+1,z,36);
    i.rim(u+5,v+5,44,w-10,h-10,3,0xaa825c);
    i.building(u+13,v+14,44,w-26,h-29,top-44,0x366679,levels,7);
    // Metallic vertical fins break up the glazed facade.
    for(int j=0;j<4;++j) {
        float a=u+14+j*(w-30)/3,b=v+14+j*(h-32)/3;
        i.prism(a,v+h-15,44,3,3,top-43,ceramic,0xffd591,0xbb7d53);
        i.prism(u+w-13,b,44,3,3,top-43,ceramic,0xffd591,0xc08355);
    }
    const float r=top+4;
    i.prism(u+10,v+11,r,w-20,h-23,4,0xffebba,0xffd384,0xbc8150);
    i.tile(u+16,v+17,r+4,w-32,h-35,0x779799);
    i.block(u+25,v+24,r+4,50,43,14,0x30596a);
    i.block(u+22,v+22,r+18,56,47,3,ceramic);
    cooling(i,u+43,v+31,r+21);
    mast(i,u+30,v+44,r+21,0xf3723e);
    i.panels(u+75,v+60,r+4,2);
    // Corporate sail on a dark ground. Its size follows the tower.
    const float left=u+46,front=v+h-11;
    i.front(left-4,front,top-35,34,35,0x183e4c);
    i.d.shape({i.p(left,front,top-24),i.p(left+13,front,top-5),i.p(left+13,front,top-24)},0xffdc83);
    i.d.shape({i.p(left+15,front,top-11),i.p(left+26,front,top-24),i.p(left+15,front,top-24)},0xffa24d);
    i.d.shape({i.p(left-1,front,top-26),i.p(left+27,front,top-26),i.p(left+21,front,top-31),
               i.p(left+4,front,top-31)},0xffcf64);
    i.planters(u+6,v+h+6,z,22,9);
    i.planters(u+87,v+h+6,z,24,9);
}

void trade(Iso& i,const Lot& t,const MapView& m) {
    const float u=t.u,v=t.v,w=t.w,h=t.h;
    i.shade(u,v,3,w,h,38);
    i.building(u,v,3,w,h,56,0xf2c17e,2,10);
    i.block(u-1,v+h-4,31,w+2,6,5,0xa95239);
    i.awning(u-2,v+h,30,w+4,14,0xe45b38);
    for(int j=0;j<7;++j) i.block(u+j*(w-3)/6,v+h,3,3,2,18,0xf6d79a);
    for(int j=0;j<4;++j) i.block(u+w,v+j*(h-3)/3,3,2,3,54,0xfcd697);
    i.block(u-3,v-3,59,w+6,h+6,5,0xd76943);
    i.tile(u+3,v+3,64,w-6,h-6,0xf7d294);
    i.block(u+6,v+7,64,51,60,11,0xa35337);
    i.panels(u+12,v+11,75,3);
    i.panels(u+12,v+38,75,3);
    cooling(i,u+66,v+13,64);cooling(i,u+66,v+39,64);
    i.hedge(u+19,v+h-13,64,w-35,8);
    mast(i,u+116,v+39,64,0xf9b13d);
    i.planters(u+15,v+h+18,3,38,8);
    if(!m.signedOrder) {
        i.person(u+77,v+h+21,3,brick,1.06f);
        i.person(u+85,v+h+25,3,blue,1.12f);
    }
}

void works(Iso& i,const Lot& t,const MapView& m) {
    const float u=t.u,v=t.v,w=t.w,h=t.h;
    i.shade(u,v,3,w,h,42);
    if(m.workshop==Workshop::Hours) {
        i.building(u,v,3,w,h,63,0xd9ead4,3,10);
        i.block(u+11,v+16,70,w-24,h-55,21,slate);
        i.panels(u+14,v+23,91,6);
        i.panels(u+14,v+47,91,6);
        arrival(i,u+49,v+h,3,36);
        i.hedge(u+6,v+h-11,70,w-14,8);
        i.post(u+93,v+112,70,3,16,slate);
        i.disc(u+93,v+112,86,17,0xf7e7bd);
        return;
    }
    if(m.workshop==Workshop::Equipment) {
        for(int j=0;j<2;++j) {
            float x=u+83+j*24.f;
            i.post(x,v+10,3,10,106,0xb45945);
            for(int n=0;n<3;++n) i.post(x,v+10,62+n*19.f,10,9,0xf6d698);
            i.disc(x,v+10,109,7,ink);
            for(int n=0;n<3;++n) {
                float a=std::fmod(i.time*.20f+n/3.f,1.f);
                auto p=i.p(x+31*a,v+10,113+50*a);
                i.d.oval(p.x,p.y,7+9*a,5+8*a,fade(0xfffbdb,int((1-a)*148)),13);
            }
        }
    }
    i.prism(u,v+21,3,w,h-21,52,0xffcc82,0xe4a366,0xae6644);
    i.windows(u,v+21,36,w,h-21,17,1,10);
    i.block(u-2,v+18,53,w+4,h-16,5,0x205167);
    for(int j=0;j<3;++j) {
        float x=u+j*w/3,span=w/3;
        float front=v+h+2;
        i.d.shape({i.p(x,v+19,58),i.p(x+span,v+19,74),i.p(x+span,front,74),i.p(x,front,58)},0x99c9be);
        i.d.shape({i.p(x,front,58),i.p(x+span,front,74),i.p(x+span,front,58)},0xffe0a3);
        for(int k=1;k<7;++k) {
            float a=k*(front-v-19)/7;
            i.line({x,front-a,58},{x+span,front-a,74},1.5f,0x6499a0);
        }
        i.side(x+span,v+19,58,front-v-19,16,0x3f7083);
        i.side(x+span,v+21,61,front-v-23,10,0x82b9b6);
        i.front(x+6,front-2,3,span-12,30,ink);
        if(j==0 || j==1) for(int k=0;k<5;++k)
            i.front(x+7,front-2,7+k*5.f,span-14,4,0x799196);
        i.block(x+4,front-3,30,span-8,10,3,0xffac47);
    }
    for(int j=0;j<3;++j) i.block(u+w+3,v+37+j*33.f,3,6,25,8,0x418477);
    for(int j=0;j<4;++j) i.tile(u+2+j*41.f,v+h+3,3,1.5f,31,0xffdf99);
    i.car(u+52,v+h-9,4,brick,true,true);
    for(int j=0;j<std::min(5,m.inventory);++j)
        i.packages(u+98+(j%2)*11.f,v+h+6+(j%3)*7.f,3,11);
    i.person(u+33,v+h+20,3,brass,1.25f);
}

void treasury(Iso& i,const Lot& t) {
    const float u=t.u,v=t.v,h=t.h,w=t.w;
    i.shade(u,v,3,w,h,36);
    i.building(u,v+6,3,w,h-9,65,0xf1d6a2,3,7);
    for(int j=0;j<6;++j) {
        float x=u+j*(w-6)/5;
        i.prism(x,v+h-4,3,6,4,63,0xffefc9,0xffe0a6,0xb0896b);
        i.prism(u+w-1,v+6+j*17.f,3,3,5,63,0xffefc9,0xffe0a6,0xaa825c);
    }
    i.prism(u-4,v+1,66,w+8,h+1,7,0xffecbd,0x459384,0x206060);
    i.prism(u+1,v+7,73,w-2,h-10,6,0x6eb6a2,0x28817c,0x155767);
    i.tile(u+6,v+12,79,w-12,h-21,0x277074);
    i.prism(u+16,v+18,79,72,65,5,0x6cb9ac,0x558675,0x255565);
    i.prism(u+28,v+32,84,46,38,19,0xffe5aa,0xf2cd8e,0xba9674);
    i.prism(u+25,v+29,103,52,44,5,0x65aa99,0x318278,0x1b5e63);
    i.post(u+50,v+52,108,10,6,0xc38639);
    i.disc(u+50,v+52,114,6,0xffe880);
    arrival(i,u+31,v+h-2,3,40);
    i.planters(u+3,v+h+2,3,22,9);
    i.planters(u+80,v+h+2,3,20,9);
}

void blockLot(Iso& i,int n,const MapView& m) {
    const auto& t=campusLots[n];
    float u=n==0||n==1?-222.f:38.f,v=n==0||n==2?-222.f:38.f;
    i.prism(u,v,0,184,184,3,sidewalk,0xb99879,0x8b8065);
    for(float a=20;a<184;a+=24) {
        i.tile(u+a,v,3,.65f,184,0xc8c6aa);
        i.tile(u,v+a,3,184,.65f,0xc8c6aa);
    }
    if(m.highlight==n) {
        i.rim(u+1,v+1,3,182,182,4,0xffbe3f);
        i.rim(u+5,v+5,3,174,174,2,0xffffca);
    }
    i.tile(u+8,v+9,3,164,26,0x96b966);
    for(int j=0;j<4;++j) i.tree(u+22+j*44.f,v+18,3,.72f+(j%2)*.18f,j%3);
    if(n==0) {
        i.tile(-214,-180,3,47,136,0x96b967);
        for(int j=0;j<3;++j) i.tree(-191,-161+48.f*j,3,.98f+j*.08f,j==1?3:1);
        headquarters(i,t,m);
    }
    if(n==1) trade(i,t,m);
    if(n==2) works(i,t,m);
    if(n==3) {
        i.tile(u+8,v+16,3,22,154,0x8aba60);
        i.hedge(u+13,v+19,3,9,42);
        i.tree(u+18,v+78,3,.71f,0);
        treasury(i,t);
    }
    if(n!=0) {
        i.tile(u+163,v+43,3,13,126,0x88aa59);
        for(int j=0;j<3;++j) i.tree(u+169,v+49+56.f*j,3,.74f,j%2);
    }
    if(n==3) {
        for(int j=2;j<4;++j) i.tree(u+18,v+39+j*39.f,3,.71f,j==2?3:0);
    }
    i.light(u+6,v+178,3);i.light(u+178,v+7,3);
    if(n==1) {
        for(int j=0;j<2;++j) i.car(-124+j*28.f,184,3,j?0xc74432:0x386987,true);
    }
    if(n==3) {
        i.person(128,211,3,slate,1.25f); i.person(136,207,3,brick);
    }
}
void water(Drawing& d,float time) {
    d.background(0x76b6ae,0x207d8a);
    Pattern rng(641);
    for(int i=0;i<540;++i) {
        float x=rng.range(-15,1290)+std::sin(time*.7f+i)*6,y=rng.range(0,624);
        d.box(x,y,rng.range(3,30),rng.range(.9f,2.5f),fade(i%5?0xd4edd0:0x167984,int(rng.range(20,89))));
    }
    if(d.extent.x>=0 && d.extent.y>=0 && d.extent.x+d.extent.w<=1280 && d.extent.y+d.extent.h<=620) return;
    for(int j=0;j<1900;++j) {
        float x=rng.range(-770,2050),y=rng.range(-640,1320),w=rng.range(4,26);
        if((x<0 || x>1280 || y<0 || y>620) && x+w>d.extent.x && x<d.extent.x+d.extent.w &&
           y>=d.extent.y && y<=d.extent.y+d.extent.h)
            d.box(x+std::sin(time*.7f+j)*6,y,w,1.5f,fade(0xc2ebe3,45));
    }
}
void ferry(Iso& i,float u,float v,bool reverse) {
    Point q=i.p(u,v);
    auto& d=i.d;
    const float jump=1.6f*std::sin(i.time*1.56f);
    d.surface={{q.x,q.y+jump},{reverse?-1.f:1.f,0},{0,1}};
    d.oval(0,5,45,6,fade(ink,94));
    d.shape({{-95,7},{47,2},{-11,12}},fade(0xe0f4d4,148));
    d.shape({{-41,-12},{46,-12},{31,4},{-34,4}},0xfff1ca);
    d.shape({{-38,-4},{40,-4},{36,0},{-35,0}},brick);
    d.box(-29,-24,53,13,brass);
    for(int j=0;j<6;++j) d.box(-24+8.f*j,-21,6,7,ink);
    d.box(-35,-26,65,4,0xfff3cb);
    d.box(-17,-37,8,11,0xbb5437);
    d.box(11,-39,2,13,slate);
    d.box(13,-39,9,4,0xffc043);
    d.surface={};
}
} // namespace

void campus(Drawing& d,const MapView& m,float time) {
    Iso i(d,time);
    water(d,time);
    // The park is a peninsula. Its two bridges and the tramway continue off
    // the camera plane, so zooming never exposes an empty edge.
    i.prism(-920,-920,-6,1840,571,7,grass,0xad9b6b,road);
    i.prism(-920,-349,-6,570,1400,7,grass,0xad9b6b,road);
    Pattern rng(271);
    for(int j=0;j<13;++j) {
        float x=rng.range(-282,288),w=rng.range(42,94);
        i.building(-438,x,1,71,w,rng.range(28,92),0xd4d2af,4,5);
        i.building(x,-441,1,w,73,rng.range(35,73),0xd9bc92,3,5);
    }
    for(float s=-315;s<340;s+=38) {
        i.tree(s,-358,1,rng.range(.9f,1.3f),1);
        i.tree(-361,s,1,rng.range(.8f,1.4f),2);
    }
    d.grad(d.extent.x,d.extent.y,d.extent.w,d.extent.h*.36f,fade(0xffe9bd,97),fade(0xf9f3cb,0));
    i.prism(-271,-271,-14,545,545,13,lightGrass,0xd09b62,0x8d7657);
    i.rim(-270,-270,-1,543,543,8,sidewalk);
    i.rim(-260,-260,-1,523,523,12,0x7aa962);
    i.rim(-245,-245,-1,491,491,16,0xd5dbba);
    for(int j=0;j<14;++j) {
        float x=-229+35.f*j;
        if(std::abs(x)<44) continue;
        i.tree(x,-253,0,rng.range(.77f,1.18f),j%3);
        i.tree(-253,x,0,rng.range(.72f,1.14f),j%4);
    }
    i.tile(-920,-36,-1,655,72,0x3b5e66);
    i.tile(-36,-920,-1,72,655,0x3b5e66);
    lane(i,-920,0,1188,true);lane(i,0,-920,1188,false);
    for(int n=0;n<2;++n) {
        bool across=bool(n);
        for(float v:{-300.f,-414.f,-549.f,131.f}) {
            if(across) i.car(10,v+18*std::sin(time*.31f),0,n?0xe87937:0x5bc1ab,true,v<-500);
            else i.car(v+22*std::sin(time*.32f),10,0,v>-250?0xe27a4e:0xffdb8d,false,v<-385);
        }
        for(int j=0;j<4;++j) {
            i.light(across?-31:-282-j*37.f,across?-282-j*37.f:-31,0,29);
        }
    }
    for(float t:{-72.f,72.f,-206.f,204.f}) {crossing(i,t,0,true);crossing(i,0,t,false);}
    blockLot(i,0,m);
    i.disc(0,0,0,60,road);i.disc(0,0,0,42,sand);
    i.disc(0,0,0,37,grass);i.fountain(0,0,1,29);
    i.person(-28+std::sin(time*.34f)*15,30,0,brick,1.2f);
    i.person(-28,84+std::sin(time*.4f)*32,0,ink,1.17f);
    i.person(29,-61+std::sin(time*.31f)*14,0,0xffe7ac,1.1f);
    blockLot(i,1,m);
    blockLot(i,2,m);
    blockLot(i,3,m);
    for(int j=0;j<15;++j) {
        float a=-242+j*35.f;
        if(std::abs(a)<34) continue;
        i.tree(251,a,0,rng.range(.65f,1.1f),j%4);
        i.tree(a,255,0,rng.range(.71f,1.05f),j%4);
        if(j%3==1) {i.light(232,a,0);i.light(a,232,0);}
    }
    i.prism(-68,258,-1,121,27,2,0xd7aa71,0xb68254,0x845237);
    for(int n=0;n<7;++n) i.post(-58+n*17.f,282,1,2,9,slate);
    i.prism(257,-49,-1,24,106,2,0xd7aa71,0xb68254,0x845237);
    for(int n=0;n<6;++n) i.post(279,-38+n*17.f,1,2,9,slate);
    for(float x:{-32.f,32.f}) {
        i.light(256,x,1,27);
        i.block(260,x-3,1,3,6,6,brick);
    }
    ferry(i,-28+std::sin(time*.085f)*82,329,false);
    ferry(i,328,-67+std::sin(time*.082f)*44,true);
}
} // namespace iso
} // namespace gui
