#include "isometric.hpp"

#include <algorithm>
#include <vector>

namespace gui {
namespace iso {
namespace {
struct District {
    float u,v;
    int site;
};
void bank(Iso& i,float u,float v,int region) {
    unsigned face[]={0x437786,0x418591,0xd69967,0x376584,0x895d58,0x347e89,0xc78d56,0x4f6672};
    for(int j=0;j<3;++j) {
        float x=u-67+j*44.f,y=v-45+(j%2)*32.f,h=91.f+36*((j+region)%3);
        i.shade(x,y,2,40,68,36);
        i.building(x,y,2,40,68,h,face[region],8,4);
        i.block(x+7,y+6,h+5,25,49,13,0x4c686e);
        i.block(x+13,y+17,h+18,12,29,10,0xabc0a8);
        i.post(x+18,y+26,h+28,1.8f,24,0x734e42);
        i.disc(x+18,y+26,h+52,3,0xffa355);
    }
    i.building(u-57,v+55,2,114,21,16,0xffdf96,1,8);
}
void exchange(Iso& i,float u,float v,int region) {
    Paint roof=region%2?teal:brick;
    for(int n=0;n<2;++n) for(int j=0;j<2;++j) {
        float x=u-70+j*69.f,y=v-69+n*71.f;
        i.shade(x,y,2,62,56,24);
        i.building(x,y,2,61,50,45,0xffdd91,2,5);
        i.prism(x-2,y-1,48,65,53,6,0xe79452,roof,0x873f37);
        i.block(x+8,y+8,54,45,35,6,roof);
        i.awning(x,y+50,18,63,9,roof);
        i.person(x+45,y+65,3,slate);
    }
    i.post(u-1,v-5,54,5,27,0xfeb144);
}

void hall(Iso& i,float u,float v) {
    i.shade(u-55,v-61,2,117,94,45);
    for(int n=0;n<3;++n) i.block(u-64+n*4.f,v-52,2+n*4.f,128-n*8.f,97-n*4.f,4,0xefd499);
    i.prism(u-53,v-49,14,106,72,41,0xffedba,0xcaa767,0x965b39);
    for(int n=0;n<8;++n) i.post(u-45+13*n,v+25,14,4,37,0xffdf97);
    i.block(u-57,v-53,51,114,87,6,0xffd583);
    i.prism(u-52,v-51,57,103,81,5,0x6cb096,0x207377,0x254e59);
    for(int j=0;j<8;++j) {
        float r=40.f*std::sqrt(1-.015f*j*j);
        i.post(u,v-10,62+j*5.f,r,5,j<2?0x37636a:0x448c84);
    }
    i.post(u,v-10,102,7,12,0xd48636);i.post(u,v-10,114,1.7f,16,0xffefc5);
    i.hedge(u-69,v-58,2,8,112);
    i.hedge(u+61,v-58,2,8,112);
    for(float n:{-46.f,46.f}) i.tree(u+n,v+51,2,.83f,2);
}
void campusSite(Iso& i,float u,float v,int sites) {
    i.tile(u-75,v-76,2,148,151,0x90c679);
    i.tile(u-60,v-60,2,120,113,0xf1dca4);
    i.building(u-49,v-49,2,85,80,38,0xffd692,2,7);
    i.building(u-38,v-37,44,61,57,66,0x417b82,4,5);
    i.prism(u-40,v-39,112,65,61,5,0xffedae,brass,brick);
    i.block(u-25,v-32,117,33,28,10,slate);
    i.post(u-6,v-16,127,2,24,slate);
    auto q=i.p(u-6,v-16,151);
    i.d.shape({q,{q.x+20,q.y+5},{q.x,q.y+9}},0xf76632);
    if(sites>1) i.building(u+39,v-42,2,27,82,53,0x97bcac,3,3);
    i.fountain(u+19,v+48,3,19);
    for(int j=-2;j<=2;++j) i.tree(u+29*j,v+68,2,.6f,j==1?3:1);
}
void technology(Iso& i,float u,float v,int region) {
    i.block(u-63,v-69,2,127,108,12,slate);
    i.building(u-52,v-56,14,47,86,72,0x82b7b0,4,5);
    i.building(u+11,v-33,14,47,71,44,0x4e8494,3,5);
    i.panels(u+14,v-26,62,3);i.panels(u+14,v-1,62,3);
    i.post(u-28,v-12,89,8,13,slate);
    i.disc(u-28,v-12,104,29,0xffe2b4);
    i.post(u-28,v-12,104,1.7f,21,0x985938);
    for(int j=0;j<6;++j) i.tree(u-58+23*j,v+56,2,.75f,j==region?3:0);
}

void docks(Iso& i,float u,float v) {
    i.prism(u-135,v-66,-4,293,135,8,0x889d99,0x817569,0x524944);
    for(int j=0;j<3;++j) {
        float x=u+j*93.f-93;
        i.shade(x-9,v-40,4,24,70,28);
        i.line({x-14,v-45,3},{x,v-56,106},5,0x9b4033);
        i.line({x+14,v-45,3},{x,v-56,106},5,0xde6637);
        i.line({x,v-3,4},{x,v-56,79},6,0xdd7135);
        i.line({x,v+11,77},{x,v-126,77},7,0x974833);
        i.line({x,v-56,107},{x,v-124,78},2.2f,0xe97e37);
        i.line({x,v-56,107},{x,v+11,78},2.2f,0xe97e37);
        i.line({x,v-102,78},{x,v-102,34},1.8f,slate);
        i.block(x-5,v-110,30,10,14,6,brick);
        i.block(x-10,v-57,68,20,20,15,brass);
    }
    const unsigned c[]={0xd25c36,0x366577,0xf7ac44,0x257277,0xe9cc85};
    for(int y=0;y<3;++y) for(int x=0;x<8;++x) {
        int level=(x+y)%3+1;
        for(int n=0;n<level;++n) i.block(u-122+x*32.f,v+y*20.f,4+n*12.f,30,15,12,c[(x+y+2*n)%5]);
    }
}

// A landmark and its gardens share a double block on the regular street grid.
// Sidewalks and access paths open onto the neighbouring streets, never water.
void plaza(Iso& i,const District& lot,const MapView& m) {
    const float u=lot.u,v=lot.v;
    const bool warm=m.region==1 || m.region==2 || m.region>=6;
    Paint grassTone=warm?0xb5c976:m.region==3?0x7da888:0x8fbd75;
    i.tile(u-139,v-139,0,278,278,sidewalk);
    i.tile(u-130,v-130,0,260,260,grassTone);
    i.tile(u-17,v-135,0,34,270,0xe5d8b4);
    i.tile(u-135,v-17,0,270,34,0xe5d8b4);
    i.rim(u-98,v-98,0,196,196,10,0xf3e0b4);
    i.rim(u-85,v-85,0,170,170,4,slate);
    for(int n=-4;n<=4;++n) if(n) {
        const int kind=m.region==3 || m.region==4?2:(n+4+m.region)%4;
        i.tree(u+n*28,v-116,0,.74f,kind);
        i.tree(u-116,v+n*28,0,.72f,kind);
    }
    // The back of each square has a distinct silhouette. Merchants have rows
    // of market stalls; the campus has a little gatehouse and flagpoles.
    if(lot.site==int(Site::Exchange)) {
        for(int n=0;n<3;++n) {
            float x=u+27+n*32.f;
            i.block(x,v-122,1,27,22,16,ceramic);
            i.awning(x,v-100,14,27,6,n==1?teal:brick);
            i.block(x-1,v-124,17,29,25,3,n==1?teal:brick);
        }
    }
    i.prism(u-82,v-82,0,164,164,2,0xe5d9ba,0xc29562,0x91745a);
    if(m.highlight==lot.site) i.rim(u-86,v-86,2,172,172,5,0xffbe3a);
    for(float side:{-1.f,1.f}) {
        i.hedge(u+side*55-29,v+113,0,53,9);
        i.hedge(u+111,v+side*55-26,0,9,53);
        i.light(u+side*18,v+105,0,23);
        i.light(u+105,v+side*18,0,23);
    }
}
void foreground(Iso& i,const District& lot,const MapView& m) {
    const float u=lot.u,v=lot.v;
    for(float side:{-1.f,1.f}) for(float t:{99.f,125.f}) {
        i.tree(u+side*112,v+t,1,.67f,(m.region+1)%3);
        i.tree(u+t,v+side*111,1,.59f,m.region%3);
    }
    i.person(u+7,v+105+std::sin(i.time*.46f+u)*24,0,brick);
    i.person(u+114+std::sin(i.time*.6f+v)*13,v-6,0,teal);
    for(float n:{-1.f,1.f}) {
        // Park benches flank the path.
        i.block(u+105,v+55*n-13,1,6,26,5,0xb47c45);
        i.block(u+109,v+55*n-13,6,2,26,5,0xd29558);
    }
    if(lot.site==int(Site::Campus)) {
        for(int j=0;j<3;++j) {
            float x=u-44+j*12.f;
            i.post(x,v+98,0,1.1f,35,slate);
            Point q=i.p(x,v+98,35);
            i.d.shape({q,{q.x+7,q.y+1},{q.x+8,q.y+6},{q.x,q.y+7}},j==0?brick:j==1?teal:brass);
        }
        i.block(u+26,v+89,0,22,19,16,teal);
        i.block(u+23,v+87,16,28,23,3,ceramic);
    }
}
void promenade(Iso& i,int region) {
    i.tile(-1200,180,0,2400,57,0x93bb70);
    i.tile(-1200,218,0,2400,19,0xe9d4a3);
    for(int n=-6;n<=6;++n) {
        float x=n*153.f+11;
        bool bridge=n==-2 || n==1;
        if(bridge) i.tile(x-15,165,0,30,75,road);
        for(int j=0;j<5;++j) {
            float a=x-63+j*31.f;
            if(bridge && std::abs(a-x)<25) continue;
            if(j==2) i.light(a,221,1,25);
            else i.tree(a,197,1,.56f,(region+j)%4);
            i.post(a,235,0,1.75f,8,slate);
            if(j%2==1) i.person(a+8*std::sin(i.time*.5f+n),225,0,brick,.85f);
        }
        i.tile(x-76,180,0,53,5,0xecd3a1);
        i.tile(x+23,180,0,53,5,0xecd3a1);
    }
}

void neighborhood(Iso& i,int col,int row,float u,float v,int region) {
    Pattern rng(4259u+unsigned(713*col+997*row+region*139));
    unsigned walls[]={0xf5b974,0xe1b497,0xeed9b0,0x759aa4,0xc9bd9c,0x95bfae};
    const int cluster=(col*3+row*5+region+90)%9;
    if(cluster==1 || cluster==4) {
        // Low residential blocks break up the silhouette of the office towers.
        i.tile(u-62,v-62,0,124,124,0xe5d1a2);
        i.tile(u-56,v-56,0,112,112,0xa9c276);
        for(int a=0;a<2;++a) for(int b=0;b<2;++b) {
            float x=u-50+a*56.f,y=v-50+b*55.f;
            Paint roof=region==3 || region==4?blue:region==2 || region==6?0xb47746:brick;
            if(a==1 && b==1) {
                i.tree(x+14,y+19,1,.86f,region%4);
                i.hedge(x,y+43,1,44,7);
                continue;
            }
            i.shade(x,y,1,42,34,11);
            i.block(x,y,1,42,34,22,0xffe0a1);
            i.front(x+9,y+34,1,10,16,slate);
            i.front(x+26,y+34,9,10,8,blue);
            i.side(x+42,y+5,7,24,9,glass);
            i.prism(x-3,y-3,23,48,40,3,roof,mix(roof,ink,.15f),0x8d5442);
            i.block(x+4,y+3,26,33,28,5,roof);
            i.block(x+12,y+8,31,17,19,4,roof);
        }
        return;
    }
    if(cluster==0 || cluster==5) {
        i.tile(u-57,v-57,0,114,114,0xa7c96b);
        i.disc(u,v,1,34,0x419e91);
        for(int n=0;n<8;++n) {
            float a=n*pi/4;
            i.tree(u+std::cos(a)*46,v+std::sin(a)*46,1,.87f,n%3);
        }
        return;
    }
    i.tile(u-63,v-63,0,126,126,0xdacfb1);
    for(int a=0;a<2;++a) for(int b=0;b<2;++b) {
        float x=u-55+a*55.f,y=v-55+b*56.f,w=rng.range(29,49),h=rng.range(27,49);
        float z=rng.range(20,69);
        if(row<0) z+=rng.range(2,38);
        Paint wall=walls[int(rng.next()*6)];
        i.shade(x,y,1,w,h,z*.4f,57);
        i.block(x,y,1,w,h,z,wall);
        i.tile(x+3,y+3,z+1,w-6,h-6,mix(wall,slate,.17f));
        for(float k=5;k<z-3;k+=10) {
            i.front(x+3,y+h,k,w-6,4,0x47707b);
            i.side(x+w,y+3,k,h-6,4,0x2f5964);
            if(rng.next()>.64f) i.front(x+5,y+h,k,w*.26f,4,0xffcb69);
        }
        i.block(x+w*.24f,y+h*.28f,z+1,w*.39f,h*.41f,5,0xa89e8a);
    }
    i.tree(u+38,v+55,1,.63f,1);
}
} // namespace

void city(Drawing& d,const MapView& m,float time) {
    Iso i(d,time,cityCamera);
    Pattern rng(57491);
    Paint ground=m.region==2||m.region==6?0xc2bc7e:m.region==3?0x92b990:0x91bb78;
    d.background(ground,mix(ground,0x259b97,.32f));
    // The streets meet the riverwalk at two cable-stayed bridges.
    for(int n=-9;n<=9;++n) {
        float t=n*153.f+11;
        i.tile(-1500,t-14,0,3000,28,road);
        i.tile(t-14,-1500,0,28,3000,road);
        for(int j=-10;j<11;++j) {
            i.tile(j*56.f,t,0,24,1.5f,0xffe3a1);i.tile(t,j*56.f,0,1.5f,24,0xffe3a1);
        }
    }
    i.tile(-1400,239,0,2800,212,0x25828c);
    i.tile(-1400,244,0,2800,199,0x52b4b0);
    for(int n=0;n<260;++n) {
        float u=rng.range(-680,850),v=rng.range(248,438);
        i.tile(u+5*std::sin(n+time),v,0,rng.range(8,37),2,fade(n%2?0xfff3ba:0x107189,87));
    }
    promenade(i,m.region);
    for(int n=0;n<2;++n) {
        float x=n?164.f:-295.f;
        i.prism(x-20,180,0,40,284,8,0x586a71,0xd4ba81,0x3e6570);
        for(float v=184;v<462;v+=28) i.tile(x-1,v,8,2,14,0xffde8d);
        for(float u:{x-19,x+19}) i.line({u,180,8},{u,464,8},2,0xffdf96);
        for(float v:{258.f,398.f}) {
            for(float u:{x-19,x+19}) {
                i.post(u,v,6,3.7f,93,0xefd599);
                for(int j=-4;j<=4;++j)
                    i.line({u,v,94},{u,v+j*17.f,9},1.2f,0xf9e8bc);
            }
            i.block(x-22,v-2,80,44,4,5,0xffefb9);
        }
        i.car(x-16,294+33*std::sin(time*.7f+n),8,brick,true);
    }
    const float u=-156+64*std::sin(time*.12f);
    i.block(u,321,0,91,23,11,slate);
    i.block(u+5,324,11,18,18,14,ceramic);
    for(int n=0;n<3;++n) i.block(u+28+n*19.f,323,11,17,19,12,n?brick:brass);

    std::vector<District> districts;
    const auto view=d.extent;
    for(int r=-9;r<=9;++r) for(int c=-9;c<=9;++c) {
        float a=c*153.f-65,b=r*153.f-65;
        const auto q=i.p(a,b);
        if(q.x<view.x-135 || q.x>view.x+view.w+135 || q.y<view.y-95 ||
           q.y>view.y+view.h+158 || (b>198 && b<485)) continue;
        bool close=false;
        for(auto pt:cityCenters) if(std::abs(pt.x-a)<138 && std::abs(pt.y-b)<138) close=true;
        if(!close) districts.push_back({a,b,-1});
    }
    for(int j=0;j<6;++j) districts.push_back({cityCenters[j].x,cityCenters[j].y,j});
    std::sort(districts.begin(),districts.end(),[](const District& a,const District& b){
        return a.u+a.v==b.u+b.v?a.u<b.u:a.u+a.v<b.u+b.v;
    });
    for(const auto& dist:districts) {
        const float x=dist.u,y=dist.v;
        if(dist.site<0) {
            neighborhood(i,int(std::round(x/153)),int(std::round(y/153)),x,y,m.region);
            if(x>-300 && y<100) i.car(x-32+16*std::sin(time*.41f+y),y+67,0,x>0?brick:ceramic);
            continue;
        }
        if(dist.site!=int(Site::Port)) plaza(i,dist,m);
        else if(m.highlight==dist.site) i.rim(x-139,y-70,0,301,143,6,0xffbe3a);
        switch(Site(dist.site)) {
            case Site::Campus:campusSite(i,x,y,m.sites);break;
            case Site::Port:docks(i,x,y);break;
            case Site::Bank:bank(i,x,y,m.region);break;
            case Site::Exchange:exchange(i,x,y,m.region);break;
            case Site::CityHall:hall(i,x,y);break;
            case Site::Innovation:technology(i,x,y,m.region);break;
        }
        if(dist.site!=int(Site::Port)) foreground(i,dist,m);
    }
    d.grad(view.x,view.y,view.w,view.h*.21f,fade(0xffebbe,110),fade(0xfff3c0,0));
}
} // namespace iso
} // namespace gui
