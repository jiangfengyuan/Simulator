#include "model.hpp"

namespace gui { namespace gfx {
namespace {
const Palette chalk{0xf6e9cf,Stone},blueTile{0x294249,Slate},timber{0x744327,Wood},
    iron{0x304446,Steel},jade{0x166252,Paint},vermilion{0xb8381c,Paint},
    window{0x365c68,Glass},sandstone{0xc8b698,Stone},gold{0xe4a648,Steel};
}

// A row of three shophouses. The upper storeys overhang a continuous
// colonnade. The produce tables and awning face the public street.
void Builder::arcades() {
    box(0,-12,.06f,212,164,1.75f,chalk);
    for(int i=-1;i<=1;++i) {
        Group shop(pose,{69.f*i,-24,1.81f});
        const float roof=i?58:78;
        const Palette stucco=i<0?Palette{0xe3a580,Stone}:i?Palette{0xc0d3ba,Stone}:chalk;
        const Palette canvas=i<0?jade:i>0?Palette{0xe19a31,Fabric}:vermilion;
        box(0,-10,0,68,100,roof,stucco);
        box(0,50,22,68,20,roof-22,stucco);
        box(0,39,0,63,3,19,window);
        for(int k=-2;k<=2;++k) box(k*14.f,41,0,1.2f,2,20,timber);
        for(float sign:{-1.f,1.f}) {
            box(30*sign,56,0,5,6,22,stucco);
            box(30*sign,56,0,6.4f,7.2f,6,sandstone);
            box(30*sign,56,19,7.5f,8,3,stucco);
            box(34*sign,0,roof,1.5f,119,4,stucco);
        }
        box(0,60,22,62,2,8,jade);
        box(0,61.2f,29,62,.8f,1,gold);
        for(int f=0;f<(i?1:2);++f) {
            const float z=33+f*19.f;
            for(int n=0;n<2;++n) {
                Group wall(pose,n?V3{34,0,z}:V3{0,60,z},n?-pi/2:0);
                const int bays=n?3:1;
                for(int k=-bays;k<=bays;++k) {
                    const float u=k*(n?16.f:20.f);
                    box(u,0,0,9,1.1f,13,window);
                    box(u,.7f,0,.94f,.7f,13,chalk);
                    box(u,1,-1,13,3,1.5f,chalk);
                    for(float sign:{-1.f,1.f}) box(u+sign*5.9f,1,0,2.8f,1.7f,13,jade);
                }
            }
        }
        box(0,0,roof,66,116,.62f,{0xb48164,Brick});
        for(float y:{-59.f,59.f}) {
            box(0,y,roof-5,69,6,3,stucco);
            box(0,y,roof,67,3,5,stucco);
            box(0,y,roof+5,39,3,3,stucco);
            box(0,y,roof+8,21,3,2,stucco);
            box(0,y,roof+10,23,4,1.5f,jade);
        }
        // The roof terraces share the shop footprint but have separate
        // staircases, water tanks and small kitchen gardens.
        box(-9,-35,roof+.62f,31,28,14,stucco);
        box(-9,-35,roof+14.62f,34,31,1.5f,blueTile);
        box(-10,-21,roof+.62f,8,1,12,timber);
        tube({18,-41,roof+.62f},{18,-41,roof+12},7.5f,iron,12);
        for(float h:{3.f,10.f,12.f})
            tube({18,-41,roof+h},{18,-41,roof+h+1},7.8f,sandstone,12);
        if(detail) for(int j=0;j<4;++j) {
            const float x=-23+j*15.f;
            box(x,46,roof+.62f,14,10,3,timber);
            tree(x,46,roof+3.62f,12,true);
        }
        if(i==0) {
            // Trellis casting stripes across the central rooftop.
            for(float x:{-21.f,21.f}) for(float y:{-5.f,29.f})
                box(x,y,roof+.62f,2,2,15,timber);
            for(int k=-4;k<=4;++k) box(k*5.f,12,roof+15,2.75f,41,1.9f,timber);
            box(0,12,roof+1,16,18,4,chalk);
            for(float side:{-1.f,1.f}) box(side*13,12,roof+1,5,18,3,jade);
        } else if(detail) {
            tube({0,14,roof+1},{0,14,roof+16},.8f,iron,5);
            tube({0,14,roof+13},{0,14,roof+17},15,canvas,10,.08f);
            tube({0,14,roof+.62f},{0,14,roof+6},7,chalk,10);
            for(int k=0;k<4;++k) box(11*std::cos(k*pi/2),14+11*std::sin(k*pi/2),
                                       roof+.62f,5,5,3.5f,timber);
        }
        if(i==1) {
            box(34,0,8,1,91,10,window);
            box(35,0,19,1,98,2,jade);
            for(int k=-4;k<=4;++k) box(35,k*10.f,8,1,1.7f,10,chalk);
            for(float y:{-54.f,52.f}) tube({35,y,0},{35,y,roof+1},.92f,iron,6);
        }
        // A narrow pool of warm light stays under the awning at night.
        fixture({0,52,15},33,{1.8f,1,.4f,0});
        for(int k=-5;k<=5;++k) {
            const float u=k*5.8f;
            const auto cloth=k%2?chalk:canvas;
            face({u-2.9f,61,22},{u+2.9f,61,22},{u+2.9f,81,16},{u-2.9f,81,16},cloth);
            box(u,81,13,5.8f,1,3,cloth);
        }
        for(int k=-1;k<=1;++k) {
            box(k*17.f,70,0,15,10,5,timber);
            box(k*17.f,70,5,14,9,2,k==0?gold:k<0?vermilion:Palette{0x739434,Leaves});
        }
        if(activity) person(i*14.f,85,0);
    }
}

// Sawtooth north lights, a shared steam line and a gantry over the
// loading court make the production site readable from the city camera.
void Builder::millYard() {
    const Palette brick{0xb35132,Brick},roof{0x566773,Steel},yellow{0xf4a12d,Paint};
    box(0,-18,.05f,217,165,1,{0x8b8a7d,Concrete});
    for(int i=0;i<2;++i) {
        Group hall(pose,{i*93.f-35,-31,1.05f});
        box(0,0,0,88,122,42,brick);
        for(int k=0;k<4;++k) {
            const float y=-61+k*30.5f;
            face({-45,y,42},{45,y,42},{45,y+29,57},{-45,y+29,57},roof);
            box(0,y+29.5f,42,89,2,15,{0x98bec1,Glass});
            for(int j=-3;j<=3;++j) box(j*13.f,y+30.6f,42,1.5f,1,15,iron);
            for(float sign:{-1.f,1.f}) {
                const float x=sign*44;
                const V3 a{x,y,42},b{x,y+29,42},c{x,y+29,57};
                if(sign>0) face(a,b,(b+c)*.5f,c,brick);
                else face(b,a,(a+c)*.5f,c,brick);
            }
            box(44,14+y,13,1.4f,21,21,window);
            box(45,14+y,22,1,21,1.3f,sandstone);
            box(45,14+y,13,1,1,21,sandstone);
        }
        for(int j=-1;j<=1;++j) {
            const float u=j*27.f;
            box(u,61,0,21,2,24,iron);
            box(u,62,1,17,2,21,j==0?window:roof);
            box(u,61,29,21,2,8,window);
            box(u,66,24,24,11,1.5f,roof);
            if(detail && j) for(int n=1;n<7;++n) box(u,63,3.f*n,17,.6f,.6f,sandstone);
        }
    }
    for(float y:{-72.f,-12.f}) {
        tube({-95,y,1},{-95,y,109},10,brick,14,.59f);
        for(int i=0;i<4;++i) tube({-95,y,94+i*9.f},{-95,y,103+i*9.f},6.7f,i%2?brick:chalk,14);
        tube({-95,y,130},{-95,y,131},7,iron,14);
        tube({-95,y,24},{-75,y,24},4,roof);
    }
    tube({-95,-72,28},{-95,-12,28},3,sandstone);
    for(float y:{53.f,76.f}) box(0,y,39,155,6,6,yellow);
    for(float x:{-64.f,67.f}) {
        for(float y:{53.f,76.f}) {
            box(x,y,.11f,8,16,5,iron);
            box(x,y,5,5,6,34,yellow);
            tube({x,y,17},{x*.77f,y,39},2,yellow,5);
        }
        box(x,64,39,6,29,6,yellow);
    }
    box(-8,64,45,27,31,5,iron);
    for(float x:{-16.f,0.f}) tube({x,64,19},{x,64,44},.67f,iron,5);
    box(-8,64,16,21,5,3,yellow);
    for(int k=-2;k<=2;++k) box(-86.f,44+k*11.f,1.1f,13,10,10,timber);
    car(-9,64,1.05f,0,true);
    if(activity) {person(25,57,1.05f);person(31,60,1.05f);}
}

// Four sloping roof faces meet a short ridge. Lift the corner tips
// separately from the main eaves to preserve the silhouette at small scales.
namespace {
void tiledRoof(Builder& b,float z,float w,float d,float rise) {
    const float ridge=w*.49f;
    for(float sign:{-1.f,1.f}) {
        Group side(b.pose,{0,0,z},sign>0?0:pi);
        const V3 l{-w,d,0},r{w,d,0},top{ridge,0,rise},end{w,-d,0};
        b.face(r,l,{-ridge,0,rise},top,blueTile);
        b.face(end,r,(r+top)*.5f,top,blueTile);
        b.box(0,d,-1.9f,w*2,1.7f,2,timber);
        b.box(w,0,-1.9f,1.7f,d*2,2,timber);
        for(float i:{-1.f,1.f}) {
            const V3 e{i*w,d,0},tip{i*(w+4),d+3,4};
            b.tube({i*ridge,0,rise},e,1.2f,blueTile,6);
            b.tube(e,tip,1.3f,blueTile,6,.68f);
        }
    }
    b.box(0,0,z+rise-1,ridge*2+4,2.4f,2.1f,blueTile);
}
void lantern(Builder& b,float x,float y,float z) {
    b.tube({x,y,z-7},{x,y,z+6},1,gold,5);
    b.oval(x,y,z,3.6f,3.6f,4.6f,vermilion,4,8);
    b.tube({x,y,z-5},{x,y,z-4},2.3f,{0xff7c21,Bulb},7);
}
}

void Builder::lakeside(int lot) {
    // A continuous row of whitewashed tea shops, stepped down to the
    // landing on the middle block. Walkways remain clear on all sides.
    const int count=lot==0?2:3;
    for(int i=0;i<count;++i) {
        const float x=(i-(count-1)*.5f)*(count==2?112.f:76.f);
        Group shop(pose,{x,-22.f-(i%2)*14.f,1.52f});
        const int levels=(i+lot)%2?2:1;
        const float roof=levels*21.f;
        box(0,0,0,68,104,roof,chalk);
        for(int j=0;j<levels;++j) {
            const float z=j*21.f;
            box(0,52,z,58,2,17,timber);
            box(0,53,z+3,55,1.2f,11,window);
            for(int k=-3;k<=3;++k) box(k*8.f,54,z,1.5f,1,17,timber);
            for(int k=-2;k<=2;++k) {
                box(34,k*18.f,z+5,1,11,11,timber);
                box(35,k*18.f,z+6,1,9,9,window);
            }
            box(0,57,z+17,71,17,2,blueTile);
        }
        for(float side:{-1.f,1.f}) {
            box(side*30,62,0,2,2,17,timber);
            lantern(*this,side*23,63,12);
        }
        box(0,63,1,47,8,5,timber);
        tiledRoof(*this,roof+1,39,56,17);
        if(activity) person(-11,75,.08f);
    }
    box(0,105,1.53f,250,38,.7f,sandstone);
    for(float x:{-97.f,96.f}) {
        tree(x,88,2.23f,51);
        if(detail) bench(x-15,97,2.23f);
    }
    if(!lot) for(float side:{-1.f,1.f}) {
        Group stall(pose,{side*58,80,2.23f});
        box(0,0,0,32,15,6,timber);
        for(float x:{-14.f,14.f}) box(x,-5,5,1,1,13,timber);
        tube({-14,-5,17},{14,-5,17},1,timber,6);
        lantern(*this,-9,-5,12);lantern(*this,9,-5,12);
        for(float x:{-10.f,0.f,10.f}) tube({x,3,6},{x,3,9},4,gold,8,1.1f);
        if(activity) person(7,11,.1f);
    }
    if(lot) for(int i=-4;i<=4;++i) {
        box(i*27.f,119,2.23f,3,3,7,sandstone);
        box(i*27.f,119,7,27,2,2,sandstone);
    }
}

// Keep each selectable district at its original site. Rooflines and
// courtyard plans change without moving the player's navigation targets.
void Builder::courtyard(Site site) {
    auto hall=[&](float x,float y,float angle,float width,float depth,int levels) {
        Group building(pose,{x,y,.06f},angle);
        const float h=levels*21.f;
        box(0,0,0,width,depth,h,chalk);
        for(int f=0;f<levels;++f) {
            const float z=f*21.f;
            box(0,depth*.5f,z+3,width-8,2,14,window);
            box(0,depth*.5f,z+17,width+6,12,2.5f,blueTile);
            for(float u=-width*.5f+5;u<width*.5f;u+=11)
                box(u,depth*.5f+1,z,2.3f,2,18,timber);
            for(float side:{-1.f,1.f}) {
                box(side*width*.5f,0,z+7,1,depth*.65f,9,window);
                box(side*width*.5f,0,z+16,1.8f,depth*.72f,1.5f,timber);
            }
        }
        tiledRoof(*this,h,width*.5f+4,depth*.5f+5,depth*.21f);
    };
    if(site==Site::Bank) {
        tower(-44,-26,.06f,103,120,3,0,false);
        tower(61,-24,.06f,72,109,2,4,false);
        for(int i=-2;i<=2;++i) tube({-44+i*19.f,45,0},{-44+i*19.f,45,30},3,chalk,9);
        box(-44,41,30,99,23,4,chalk);
        for(int i=0;i<4;++i) box(-44,52+i*4.f,0,99+i*4.f,5,4-i*.93f,sandstone);
    } else if(site==Site::Innovation) {
        for(int k=-1;k<=1;++k) hall(k*71.f,-19,pi/2,135,56,2);
        for(int k=-3;k<=3;++k) box(k*21.f,69,.11f,18,12,7,timber);
    } else {
        const bool civic=site==Site::CityHall;
        hall(0,-56,0,177,74,civic?3:2);
        for(float side:{-1.f,1.f}) {
            hall(75*side,39,side*pi/2,81,44,1);
            tree(37*side,19,.06f,37);
        }
        if(site==Site::Exchange) {
            for(int k=-1;k<=1;++k) for(int j=0;j<=1;++j) {
                box(29.f*k,j*30.f+20,.06f,21,14,6,timber);
                box(29.f*k,j*30.f+14,6,2,2,10,timber);
                box(29.f*k,j*30.f+20,16,25,18,1,k?vermilion:gold);
            }
        } else {
            Group gate(pose,{0,64,0});
            for(float sign:{-1.f,1.f}) {
                box(sign*20,0,0,4,6,23,vermilion);
                lantern(*this,sign*14,5,14);
            }
            box(0,0,19,58,12,5,timber);
            tiledRoof(*this,24,33,13,civic?11:7);
        }
    }
    if(activity) for(int k=-1;k<=1;++k) person(k*24.f,83,.06f);
}

void Builder::lakePier() {
    // The lake has a timber landing instead of a deep-water cargo quay.
    box(0,-67,-5.6f,237,38,6.3f,sandstone);
    box(4,-22,-1.7f,35,94,2.4f,timber);
    box(0,37,-1.7f,179,34,2.4f,timber);
    for(float x:{-12.f,20.f}) {
        box(x,-13,5,1.8f,69,1.5f,timber);
        for(int k=0;k<5;++k) box(x,k*16.f-46,-6,2,2,13,timber);
    }
    for(int i=0;i<4;++i) {
        box(54+i*10.f,38,.7f,9,12,6,{0xb8793b,Wood});
        box(54+i*10.f,38,6.7f,1.7f,12,.25f,iron);
    }
    if(activity) {person(4,-12,.7f);person(35,41,.7f);}
    for(int i=-4;i<=4;++i) for(float side:{-1.f,1.f})
        tube({i*21.f,37+side*15,-5.6f},{i*21.f,37+side*15,3},1.9f,timber,6);
    {
        Group pavilion(pose,{-50,36,.7f});
        box(0,0,-6.3f,94,92,8.3f,sandstone);
        box(0,0,2,86,84,3,chalk);
        for(int floor=0;floor<4;++floor) {
            const float z=5.f+floor*29,w=32-floor*4.f;
            box(0,0,z,w*1.5f,w*1.5f,25,timber);
            for(int side=0;side<4;++side) {
                Group front(pose,{},side*pi/2);
                box(0,.75f*w,z+5,1.32f*w,2,13,window);
                for(float k:{-.92f,-.34f,.34f,.92f}) box(k*w,.92f*w,z,3,3,24,vermilion);
                if(!floor) lantern(*this,-w,w,17);
                box(0,.94f*w,z+19,w*2,3,3,timber);
            }
            tiledRoof(*this,z+23,w+12,w+8,floor==3?19:13);
        }
        tube({0,0,132},{0,0,156},2.5f,gold,7,.2f);
        for(int k=0;k<3;++k) oval(0,0,137+k*5.f,4-k,4-k,1.7f,gold,3,8);
        fixture({29,33,16},64,{2.35f,1.08f,.29f,0});
    }
    for(int i=0;i<3;++i) {
        Group boat(pose,i==0?V3{146,98,-5.6f}:i==1?V3{-178,117,-5.6f}:V3{275,5,-5.6f},
                   i==2?.94f:i==1?.23f:-.14f,i?.68f:1.f);
        // Flare the gunwales and lift the ends above the waterline.
        auto hull=[](int station,float side) {
            const float t=station/7.f;
            return V3{71*t,side*(14-12*t*t),7+7*t*t*t*t};
        };
        for(int k=-7;k<7;++k) {
            const V3 a=hull(k,-1),b=hull(k+1,-1),c=hull(k+1,1),d=hull(k,1);
            const auto keel=[](V3 p){return V3{p.x*.9f,p.y*.74f,-2};};
            face(a,b,c,d,{0xad6e40,Wood});
            face(keel(a),keel(b),b,a,iron);
            face(keel(c),keel(d),d,c,iron);
            if(detail) {tube(a,b,1.1f,timber,5);tube(c,d,1.1f,timber,5);}
        }
        for(float sign:{-1.f,1.f}) {
            const V3 a=hull(int(7*sign),-sign),b=hull(int(7*sign),sign);
            face({a.x*.9f,a.y*.74f,-2},{b.x*.9f,b.y*.74f,-2},b,a,iron);
        }
        box(-21,0,7,31,20,11,timber);
        box(-21,0,12,32,21,5,window);
        for(int j=-3;j<3;++j) {
            const auto arc=[](int a,float x) {return V3{x,12*std::sin(a*pi/6),17+7*std::cos(a*pi/6)};};
            face(arc(j,-40),arc(j,-3),arc(j+1,-3),arc(j+1,-40),blueTile);
        }
        if(!i) {
            tube({13,0,7},{13,0,92},1.3f,timber,7,.6f);
            for(int j=0;j<6;++j) {
                const float h=23.f+j*10,w=25.f-j;
                const V3 a{14-w,1,h},b{14+w,1,h},c{13+w,1,h+10},d{15-w,1,h+10};
                face(b,a,d,c,{0xd9944e,Fabric});
                tube(a,b,.74f,timber,5);
            }
            tube({13,0,87},{62,0,13},.46f,timber,5);
            tube({13,0,87},{-54,0,12},.46f,timber,5);
        }
    }
}

// Three masonry arches with a gentle rise on the pedestrian deck.
void Builder::stoneBridge() {
    const auto top=[](float y){return 1.f+29.f*(1-y*y/(186*186));};
    for(int arch=-1;arch<=1;++arch) {
        for(int i=0;i<16;++i) {
            const float y=124.f*arch+(i+.5f)*7.75f-62;
            const float u=(y-124.f*arch)/56;
            const float under=std::max(-4.f,top(arch*124.f)*.74f*(1-u*u)-2);
            box(0,y,under,52,7.76f,top(y)-under,sandstone);
            for(float side:{-1.f,1.f}) {
                box(24*side,y,top(y)-.1f,2,7.76f,5,chalk);
                if(i%3==0) box(24*side,y,top(y),3,3,8,sandstone);
            }
        }
        if(activity) person(5,124.f*arch,top(124.f*arch));
    }
}
}} // namespace gui::gfx
