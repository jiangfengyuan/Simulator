#include "isometric.hpp"

namespace gui {
namespace iso {
namespace {
// Furniture is laid out in a local coordinate system shared by the whole
// building cutaway and the closer department camera.
Paint accent(Facility f) {
    switch(f) {
    case Facility::Headquarters:return 0x257870;
    case Facility::Trade:return 0xbd5534;
    case Facility::Works:return 0x376d85;
    case Facility::Treasury:return 0x306462;
    }
    return teal;
}
void backdrop(Drawing& d,float time,bool warm) {
    d.background(warm?0x427e80:0x3f7281,0x162e3e);
    d.glow(662,278,701,414,fade(0xc5e3be,156),fade(0x8ebfad,0));
    for(int j=-42;j<58;++j) {
        float x=j*94.f+std::sin(time*.025f)*6;
        d.stroke(x-2580,-1240,x+3870,1860,1,fade(0xe6fff0,13));
        d.stroke(x+2580,-1240,x-3870,1860,1,fade(0xe6fff0,13));
    }
    d.oval(641,488,369,86,fade(0x0b2432,64),64);
}
void shell(Iso& i,float w,float h,float height,Paint wall,bool warehouse) {
    // Rear walls have exposed jambs and contrasting cornices at the open edges.
    i.shade(-w,-h,0,w*2,h*2,22,65);
    i.prism(-w-4,-h-4,-15,2*w+8,2*h+8,15,0xd9cb9d,0x9f745a,0x69514d);
    i.prism(-w-5,-h-5,-6,2*w+10,2*h+10,6,0xffe9b7,0xe8ab66,0xab6747);
    i.tile(-w,-h,0,2*w,2*h,warehouse?0xb6c1b3:0xe7bb81);
    if(warehouse) {
        for(float a=-w;a<w;a+=23) i.tile(a,-h,0,.8f,h*2,0x8ba29e);
        for(float b=-h;b<h;b+=23) i.tile(-w,b,0,w*2,.8f,0x8ba29e);
        for(float x=-w;x<w-9;x+=17) i.tile(x,h-12,0,9,3,0xffd55c);
    } else {
        for(float a=-w;a<w;a+=14) {
            i.tile(a,-h,0,.7f,2*h,0xc08d5e);
            for(float v=-h+12+std::fmod(a+w,30.f);v<h;v+=60) i.tile(a,v,0,13,.6f,0xcf9b68);
        }
        i.rim(-w+3,-h+3,0,2*w-6,2*h-6,2,0xf2cc89);
    }
    i.prism(-w-3,-h-3,0,2*w+6,4,height,0xfff1c5,0xffe5b7,0xb27952);
    i.prism(-w-3,-h-3,0,4,2*h+6,height,0xfff5c8,0xca9763,0xcbb582);
    i.front(-w,-h+1,1,2*w,height*.27f,wall);
    i.side(-w+1,-h,1,2*h,height*.27f,mix(wall,ink,.28f));
    i.front(-w,-h+1,height-6,2*w,6,wall);
    i.side(-w+1,-h,height-6,2*h,6,mix(wall,ink,.28f));
    i.block(-w-4,-h-4,height,2*w+8,6,3,0xffe6ad);
    i.block(-w-4,-h-4,height,6,2*h+8,3,0xffe6ad);
    i.front(-w,-h+1,4,2*w,1.7f,0xffc861);
    i.side(-w+1,-h,4,2*h,1.7f,0xe6a750);
    for(int j=0;j<5;++j) {
        float t=-w+8+j*(2*w-12)/5,dx=(2*w-12)/5-5;
        float z=height*.32f,wh=height*.55f;
        i.front(t,-h+1,z,dx,wh,ink);
        i.front(t+2,-h+1,z+2,dx-4,wh-4,0x75b8b7);
        i.front(t+2,-h+1,z+wh*.53f,dx-4,wh*.39f,0xb0dcc4);
        for(int b=0;b<4;++b) {
            float k=(dx-4)/4,low=wh*(.12f+.07f*((j*2+b*3)%5));
            i.front(t+2+b*k,-h+1,z+2,k-1,low,b%2?0x569596:0x81a9a3);
        }
        i.front(t+dx*.5f,-h+1,z,1.3f,wh,ink);
        i.block(t-1,-h+1,z-3,dx+2,5,2,ceramic);
        i.d.shape({i.p(t,-h+5,0),i.p(t+dx*.7f,-h+5,0),i.p(t+dx*.7f-22,-h+90,0),i.p(t-22,-h+90,0)},fade(0xffefae,67));
    }
    // Area board and an analogue clock on the side wall.
    i.side(-w+1,-h*.75f,height*.34f,h*.91f,height*.50f,0x75573f);
    i.side(-w+1,-h*.75f+2,height*.34f+2,h*.91f-4,height*.50f-4,0xffffd9);
    for(int j=0;j<5;++j) {
        float t=-h*.67f+h*.148f*j;
        i.side(-w+1,t,height*.41f,h*.087f,height*(.10f+.043f*((j+3)%5)),j%2?wall:brass);
    }
    auto clock=i.p(-w+1,h*.64f,height*.62f);
    float k=i.view.k;
    i.d.oval(clock.x,clock.y,10*k,12*k,ink);
    i.d.oval(clock.x,clock.y,8*k,10*k,0xffeac4);
    i.d.stroke(clock.x,clock.y,clock.x-4*k,clock.y-4*k,1.5f*k,ink);
    i.d.stroke(clock.x,clock.y,clock.x+1*k,clock.y-8*k,1.3f*k,ink);
    i.d.oval(clock.x,clock.y,1.5f*k,1.5f*k,brick);
}
void carpet(Iso& i,float u,float v,float w,float h,Paint c) {
    i.tile(u,v,.3f,w,h,c);
    i.rim(u+2,v+2,.5f,w-4,h-4,1.5f,0xe4bb78);
    i.rim(u+6,v+6,.5f,w-12,h-12,.8f,0xe4bb78);
}
void chair(Iso& i,float u,float v,Paint color,bool back=false) {
    i.disc(u,v,1,9,fade(ink,68));
    i.post(u,v,1,2.5f,9,ink);
    i.block(u-6,v-6,10,13,13,3,color);
    i.block(u-6,v+(back?-7:5),12,13,3,11,color);
}
void monitor(Iso& i,float x,float y,float z,bool terminal=false) {
    i.block(x+6,y-2,z,10,6,1.4f,ink);
    i.post(x+11,y,z,1.4f,6,slate);
    i.block(x,y-1,z+5,22,2,14,ink);
    i.front(x+1,y+1,z+6,20,12,terminal?0x245677:0x3f8a91);
    for(int j=0;j<4;++j) {
        if(terminal) i.front(x+3,y+1,z+8+j*2.4f,8.f+(j*5)%9,1.3f,j%2?0xa3dec0:0xffc66b);
        else i.front(x+3+j*4,y+1,z+7,3,2.f+(j*5)%9,j%2?0xffd075:0x8fe5c6);
    }
    i.block(x+2,y+6,z,18,6,1,slate);
    i.block(x+22,y+7,z,3,4,1.8f,0xe1d8ab);
}
void desk(Iso& i,float u,float v,Paint wall,bool human=true,bool code=false) {
    i.shade(u,v,.7f,46,24,9);
    i.block(u+1,v,1,3,22,18,0x31565b);
    i.block(u+31,v,1,13,21,18,wall);
    for(int j=0;j<3;++j) i.front(u+33,v+21,4.f+5*j,7,1,0xffc074);
    i.block(u,v,18,46,24,3,0xffd491);
    monitor(i,u+5,v+5,21,code);
    i.post(u+38,v+4,21,3.5f,5,brick);
    i.disc(u+38,v+4,26,2.4f,0x71392c);
    i.tile(u+32,v+11,21,10,10,0xffedbc);
    chair(i,u+21,v+32,slate);
    if(human) {
        i.person(u+21,v+30,6,code?0xeb7043:0x276579,1.47f,true);
        i.block(u+15,v+37,12,13,3,10,slate);
        i.front(u+17,v+40,19,9,1,0x779397);
    }
}
void rack(Iso& i,float u,float v,int levels,bool files,int fill=4) {
    i.shade(u,v,1,60,17,13);
    i.block(u,v,1,60,3,levels*17.f,0x785e48);
    for(int a=0;a<levels;++a) {
        float z=1+a*17.f;
        i.block(u,v,z,60,17,2,files?0xd19b65:0xeaa840);
        for(int j=0;j<4;++j) {
            if(j>=fill) break;
            if(files) {
                for(int k=0;k<3;++k) {
                    float x=u+3+j*14+k*4;
                    Paint c=(j+a+k)%3==0?0xc65a35:(a+j)%2?0x2e6870:0xf3cb77;
                    i.block(x,v+5,z+2,3.8f,9,10+float(k),c);
                    i.front(x,v+14,z+5,3.2f,2,ceramic);
                }
            } else i.packages(u+2+j*14,v+4,z+2,13,j%2?0xb16c3e:0xd68b47);
        }
    }
    for(int j=0;j<3;++j) i.block(u+j*28.5f,v+14,1,3,3,levels*17.f,files?0x896041:slate);
    i.block(u,v,1+levels*17.f,60,17,2,files?0xcd935e:brass);
}
void robot(Iso& i,float u,float v,float t) {
    i.block(u-35,v-22,1,74,48,5,slate);
    i.post(u,v,6,15,9,ink);
    i.post(u,v,15,10,14,brass);
    Point a=i.p(u,v,25),b=i.p(u-10,v+4,67),c=i.p(u+24+std::sin(t)*6,v+7,49+std::sin(t*.72f)*7);
    float k=i.view.k;
    auto& d=i.d;
    d.stroke(a.x,a.y,b.x,b.y,12*k,0xb34e24);
    d.stroke(a.x-2,a.y,b.x-2,b.y,8*k,0xf6982a);
    d.stroke(b.x,b.y,c.x,c.y,9*k,0xf89931);
    d.stroke(b.x,b.y-3,c.x,c.y-3,2*k,0xffcf6e);
    d.stroke(c.x,c.y,c.x,c.y+14*k,4*k,slate);
    d.box(c.x-5*k,c.y+11*k,10*k,4*k,ink);
    for(Point q:{a,b,c}) {
        d.oval(q.x,q.y,7*k,7*k,ink);
        d.oval(q.x-1,q.y-1,5*k,5*k,brass);
        d.oval(q.x-1,q.y-1,2*k,2*k,slate);
    }
}
void belt(Iso& i,float u,float v,float w) {
    for(int j=0;j<4;++j) i.block(u+j*(w-3)/3,v+13,0,3,6,10,ink);
    i.block(u,v,8,w,23,5,slate);
    for(float x=1;x<w-2;x+=5) i.tile(u+x,v+2,13,3,19,0x9baf9f);
    i.front(u,v+23,9,w,2.5f,0xffb243);
    for(int j=0;j<3;++j) {
        float p=std::fmod(i.time*7+j*(w-18)/3,w-18);
        i.packages(u+p,v+4,13,16);
    }
}
void settee(Iso& i,float u,float v,Paint c) {
    i.shade(u,v,0,43,16,7);
    i.block(u,v,1,43,16,7,c);
    i.block(u,v,6,43,4,12,c);
    for(int j=0;j<2;++j) i.block(u+j*39,v,4,4,16,9,c);
    i.tile(u+21,v+4,8,1,12,mix(c,ink,.25f));
}
void meeting(Iso& i,Paint wood) {
    carpet(i,-57,-42,115,103,0x28636b);
    for(int j=0;j<4;++j) {
        chair(i,-36.f+j*24,-23,0x83462c,true);
        if(j%2==0) i.person(-36.f+24*j,-23,10,0xfff3ce,1.35f,true);
    }
    i.block(-44,-10,1,12,33,18,slate);
    i.block(33,-10,1,12,33,18,slate);
    i.block(-50,-13,18,102,39,4,wood);
    for(int j=0;j<4;++j) {
        i.tile(-42.f+j*24,9,22,15,11,ceramic);
        i.post(-25.f+j*24,15,22,2.6f,5,brick);
        chair(i,-36.f+j*24,37,0x894932);
    }
    i.person(12,37,10,brass,1.45f,true);
}

void vault(Iso& i,float u,float v) {
    i.prism(u,v,1,65,42,63,0x698181,0x45565d,0x1e3b49);
    i.front(u+3,v+42,4,59,57,ink);
    i.front(u+5,v+42,6,55,53,0x557277);
    auto q=i.p(u+32,v+42,33);
    float k=i.view.k;
    auto& d=i.d;
    d.oval(q.x,q.y,22*k,25*k,0x293f4c);
    d.oval(q.x,q.y,19*k,22*k,0xb6b497);
    d.oval(q.x,q.y,17*k,20*k,0x53707b);
    for(int j=0;j<6;++j) {
        float a=pi*j/3;
        d.stroke(q.x,q.y,q.x+12*k*std::cos(a),q.y+15*k*std::sin(a),2*k,0xffc165);
    }
    d.oval(q.x,q.y,5*k,5*k,0xffda8a);
    for(int n=0;n<5;++n) i.block(u+73,v+10+n*7,1,13,6,4.f+(n%3)*4,0xffba39);
}

void contents(Iso& i,const MapView& m,Room id) {
    const auto color=accent(Facility(int(id)/3));
    switch(id) {
    case Room::Director:
        carpet(i,-65,-49,127,102,0x205964);
        rack(i,-66,-68,3,true);
        chair(i,-6,-16,0x8d4d35,true);
        i.block(-41,-2,1,16,30,19,0x8c4b30);
        i.block(17,-2,1,16,30,19,0x8c4b30);
        i.block(-46,-5,18,85,35,5,0xd9874a);
        i.block(-44,-4,23,81,32,2,0xf4c381);
        i.tile(-41,-2,25,72,27,0x285053);
        monitor(i,-9,4,25);
        i.tile(-34,3,25,19,17,0xfff1d0);i.post(25,2,25,4,6,0xffecb2);
        settee(i,30,-53,teal);chair(i,24,45,0xa15c39);
        i.post(-54,26,1,7,39,slate);i.post(-54,26,39,11,8,0xe6a047);
        break;
    case Room::Management:
        rack(i,-70,-70,3,true);
        desk(i,14,-56,color,true);desk(i,-44,-9,color,true);
        settee(i,15,14,0xc78041);i.person(24,42,1,0x275c6d,1.24f);
        break;
    case Room::Board:
        meeting(i,0xc47c4b);
        i.block(-40,-67,2,78,7,49,ink);
        i.front(-37,-60,5,72,42,0x2b5c72);
        for(int j=0;j<6;++j) i.front(-32.f+11*j,-60,8,7,7.f+(j*12)%27,j%2?0x86ceaf:0xffb861);
        break;
    case Room::Sales:
        rack(i,-67,-67,3,true);
        desk(i,9,-50,color);desk(i,-52,1,color);
        settee(i,20,24,brick);i.person(35,31,8,0xe3ae45,1.4f,true);
        break;
    case Room::Dispatch:
        rack(i,-67,-69,3,false);
        rack(i,0,-69,2,false);desk(i,-52,-26,teal);
        for(int j=0;j<3;++j) i.packages(18.f+j*16,-11,1,14);
        belt(i,-53,27,117);i.person(-53,53,1,brass,1.23f);
        break;
    case Room::Showroom:
        carpet(i,-56,-50,116,96,0xac5837);
        rack(i,-68,-67,3,false);
        for(int j=0;j<3;++j) {
            float x=-40+j*41.f;
            i.block(x-9,-13,1,23,23,19,mix(ceramic,color,.16f));
            i.prism(x-9,-13,20,23,23,2,color,color,color);
            i.post(x+2,-2,22,8,12,j%2?0xf6bf42:teal);
        }
        i.person(-17,29,1,0xfff3c6,1.5f);i.person(17,22,1,teal,1.35f);
        break;
    case Room::Production:
        if(m.workshop==Workshop::Equipment) {
            robot(i,-19,-22,i.time);
            belt(i,-54,21,114);
            i.person(49,-11,1,brass,1.44f);
        } else if(m.workshop==Workshop::Hours) {
            for(int j=0;j<2;++j) for(int k=0;k<2;++k)
                desk(i,-60.f+j*71,-59.f+k*65,color,j+k!=0,true);
        } else {
            rack(i,-60,-64,3,false);
            rack(i,7,-64,3,false);
            i.block(-38,-13,0,80,25,15,color);
            for(int j=0;j<3;++j) i.packages(-32.f+j*25,-10,15,20);
            i.person(29,21,1,color,1.46f);
            belt(i,-49,39,112);
        }
        break;
    case Room::Warehouse:
        rack(i,-63,-70,3,m.workshop==Workshop::Hours);
        rack(i,3,-70,3,m.workshop==Workshop::Hours);
        rack(i,-64,-14,2,false,std::min(m.inventory,4));
        for(int j=0;j<std::min(m.inventory,9);++j)
            i.packages(6.f+18*(j%3),-13.f+17*(j/3),2,17);
        i.person(-18,33,1,0xeb8b31,1.46f);i.car(-53,37,1,brass,false,true);break;
    case Room::Quality:
        if(m.workshop==Workshop::Equipment) robot(i,-22,-24,i.time+4);
        else rack(i,-68,-66,2,true);
        desk(i,9,-28,teal,true,true);
        i.block(-56,18,1,85,24,15,0xc1d5c5);
        for(int j=0;j<6;++j) i.post(-45.f+j*12,31,16,4,8.f+(j*7)%10,j%3?teal:brass);
        i.person(-15,46,1,0xfff9dd,1.45f);
        break;
    case Room::Capital:
        vault(i,-62,-67);desk(i,17,-19,teal);
        carpet(i,-55,5,72,54,0x834c45);
        for(int j=0;j<3;++j) i.post(-41.f+j*19,30,1,8,4.f+j*6,0xe6a339);
        break;
    case Room::Billing:
        rack(i,-61,-69,3,true);desk(i,9,-42,slate);
        i.block(-59,12,1,113,20,24,teal);i.block(-62,11,24,119,23,3,0xffd897);
        for(int j=0;j<3;++j) {
            monitor(i,-51.f+j*36,15,27,true);
            i.person(-39.f+j*37,48,1,j%2?brick:slate,1.43f);
        }
        break;
    case Room::Archives:
        for(int j=0;j<2;++j) for(int k=0;k<2;++k) rack(i,-66.f+j*69,-68.f+k*46,3,true);
        desk(i,-26,14,0xb16c3e,false);i.person(30,29,1,brick,1.35f);break;
    }
}
void lobby(Iso& i,const MapView& m) {
    carpet(i,-69,-70,134,125,accent(m.building));
    for(int j=0;j<2;++j) {
        chair(i,-19.f+41*j,-25,slate,true);
        i.person(-19.f+41*j,-24,11,j?brick:teal,1.58f,true);
    }
    i.block(-54,-14,1,108,34,23,0xb97045);
    i.block(-56,-16,23,112,38,4,ceramic);
    i.front(-51,20,5,102,12,0xe9ac5e);
    for(int j=0;j<2;++j) monitor(i,-40.f+j*52,-4,27);
    i.person(13,35,1,slate,1.68f);
    i.person(-10,43,1,0xf4ce64,1.66f);
}
} // namespace

void floor(Drawing& d,const MapView& m,float time) {
    backdrop(d,time,true);
    Iso i(d,time,floorCamera);
    const Paint wall=accent(m.building);
    i.prism(-216,-216,-24,432,432,18,0xf0d9a1,0xb57748,0x70463d);
    i.prism(-217,-217,-10,434,434,5,0xefcd9e,0xe7b36f,0x9c6146);
    i.tile(-214,-214,-4,428,428,0xcba279);
    for(int n=0;n<4;++n) {
        const float u=n==2||n==3?106.f:-106.f,v=n==1||n==3?106.f:-106.f;
        Point q=i.p(u,v);
        Iso part(d,time,{q.x,q.y,floorCamera.k});
        auto id=Room(3*int(m.building)+n);
        if(n<3) {
            bool industrial=m.building==Facility::Works && m.workshop!=Workshop::Hours;
            shell(part,94,94,70,wall,industrial);
            if(m.highlight==n) part.rim(-92,-92,1,184,184,5,0xffc43e);
            part.planters(-88,1,1,12,29);
            contents(part,m,id);
            part.planters(70,45,1,14,36);
            part.block(-93,89,1,43,4,9,wall);
            part.block(89,-93,1,4,46,9,wall);
        } else {
            lobby(part,m);
            part.planters(63,-62,1,13,93);
            part.planters(-66,66,1,94,13);
        }
    }
}
void room(Drawing& d,const MapView& m,float time) {
    backdrop(d,time,false);
    Iso i(d,time,roomCamera);
    const Paint color=accent(m.building);
    bool industrial=(m.building==Facility::Works && m.workshop!=Workshop::Hours) || m.room==Room::Dispatch;
    shell(i,125,125,85,color,industrial);
    i.planters(-116,-45,0,14,88);i.planters(51,-118,0,60,11);
    i.tree(-96,-90,1,.95f,0);
    i.post(-96,-90,1,9,13,0xb86943);
    if(industrial) {
        rack(i,-68,-119,4,false);rack(i,-2,-119,4,false);
        for(int j=0;j<3;++j) i.packages(90,-70.f+j*16,1,17);
    } else {
        rack(i,63,-87,2,true);
        i.person(85,-47,1,brick,1.45f);
    }
    // A closer, furnished view of the very same room in the cutaway.
    Iso inner(d,time,{roomCamera.x,roomCamera.y,roomCamera.k*1.28f});
    contents(inner,m,m.room);
    if(!industrial) {
        settee(i,-99,72,color);
        i.post(-111,78,1,7,2,slate);
        i.post(-111,78,3,1.2f,38,brass);
        for(int j=0;j<5;++j) i.post(-111,78,41+j*2.f,10-j*.95f,2,0xffda89);
        i.post(-74,98,1,8,13,0xc07843);
        i.post(-74,98,14,3,4,ceramic);
        i.planters(-113,112,0,47,12);
    }
    i.person(80+std::sin(time*.53f)*24,76,0,0x234753,1.45f);
    i.planters(89,41,0,18,28);
    i.planters(-41,106,0,63,13);
    i.planters(104,-10,0,15,41);
    if(m.highlight>=0) {
        auto q=location(m,m.highlight);
        d.oval(q.x,q.y,42,18,fade(0xffc43d,73));
        d.arc(q.x,q.y,41,18,0,pi*2,2,0xffcb5f);
    }
}
} // namespace iso
} // namespace gui
