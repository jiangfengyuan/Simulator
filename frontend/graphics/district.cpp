#include "model.hpp"

namespace gui { namespace gfx {
namespace {
const Palette bronze{0xbd8842,Steel}, slate{0x334b50,Slate}, copper{0x396256,Steel};
const Palette limestone{0xdacdb4,Stone}, iron{0x445053,Steel}, timber{0x99532c,Wood},lit{0xffcf83,Bulb},
      curb{0xbab6a7,Concrete}, roadbed{0x46494c,Asphalt}, rails{0xe0dfd5,Steel}, line{0xe8e3ce,Paint};
}
void Builder::tree(float x,float y,float z,float h,bool shrub) {
    Group local(pose,{x,y,z},vary(-2,2),h);
    const uint hues[][4]={
        {0x5c8737,0x789c40,0x38613e,0x94aa4d},{0x426338,0x2d6138,0x347442,0x587539},
        {0xb57223,0xad3d1c,0x903e25,0xe0a13b},{0x355247,0x52654f,0x6a7c6c,0x5f786e}};
    const int col=int(random()*4);
    if(!shrub) tube({0,0,0},{.02f,-.01f,.66f},.044f,{0x60402e,Wood},6,.55f);
    const bool bare=season==3 && !shrub && col>1;
    const int density=std::max(0,std::min(2,vegetation-1));
    const int crowns=shrub?1+density:density*3+3;
    for(int k=0;k<crowns;++k) {
        float a=k*2.4f;
        float extent=k?vary(.09f,.212f):.02f;
        float u=extent*std::cos(a),v=extent*std::sin(a);
        float z1=shrub?.28f:k?vary(.515f,.798f):.836f;
        if(k && !shrub && (bare || density>0))
            tube({0,0,.26f},{u,v,z1},.018f,{0x5b4030,Wood},4,.22f);
        if(bare) {
            tube({u*.64f,v*.64f,z1*.8f},{u*1.6f,v*.4f,z1+.12f},.011f,timber,4,.2f);
            continue;
        }
        const float r=shrub?.26f:k?vary(.13f,.198f):.224f;
        oval(u,v,z1,r,r*.94f,r*1.12f,{hues[season][k && k%3==0?(col+3)%4:col],Leaves},3+density,5+density,.22f);
    }
}
void Builder::lamp(float x,float y,float z,float h) {
    tube({x,y,z},{x,y,z+h},.56f,iron,6,.55f);
    box(x,y,z,.81f,.81f,3,iron);
    box(x,y+2,z+h,2,5,.75f,iron);
    box(x,y+3,z+h-.5f,1.6f,2.6f,.5f,lit);
    fixture({x,y+3,z+h-1.18f},h*2.84f,{2.35f,1.18f,.42f,0});
}
void Builder::bench(float x,float y,float z) {
    for(int i=0;i<4;++i) box(x,y-1.5f+i,z+2,11,.91f,.34f,timber);
    for(int i=0;i<2;++i) box(x,y-2,z+3.3f+i,11,.41f,.89f,timber);
    for(float sign:{-1.f,1.f}) {
        box(x+sign*4,y,z,.55f,3.45f,2,iron);
        box(x+sign*4,y-1.7f,z,.53f,.45f,5,iron);
    }
}
void Builder::person(float x,float y,float z,float size) {
    Group base(pose,{x,y,z},0,size);
    const uint coat=choose({0x302d30,0x704333,0x295169,0x943830,0x94aaa3,0xdab280,0xfbefe1});
    const uint skin=choose({0xa86846,0xd69c71,0x955842,0xe3b289});
    for(int i:{-1,1}) {
        tube({i*.65f,0,.4f},{i*.42f,0,3.7f},.4f,{0x343848,Fabric},5,1.13f);
        box(i*.68f,.12f,0,.93f,1.35f,.64f,iron);
        tube({i*.98f,.16f,3.4f},{i*.88f,0,5.84f},.36f,{coat,Fabric},5);
    }
    oval(0,0,4.88f,1.13f,.79f,1.84f,{coat,Fabric},4,6);
    oval(0,0,7,.79f,.81f,1,skin,3,6);
    oval(0,-.12f,7.52f,.865f,.82f,.6f,0x322b25,3,6);
}
void Builder::car(float x,float y,float z,float angle,bool van) {
    Group local(pose,{x,y,z},angle,1);
    auto body=Palette{choose({0xced2c9,0x912d1a,0x22405f,0x363639,0x939899,0xe3ab46,0x448c8d,0xe6dfca}),Trim};
    const float span=van?25.f:19.f;
    box(0,0,.8f,span,7.5f,1.45f,iron);
    box(0,0,1.8f,span+.15f,8.1f,2.6f,body);
    const float cab=van?7.6f:-.7f,w=van?6.f:10.f;
    box(cab,0,4.4f,w,7.3f,van?3.8f:2.85f,{0x234455,TintedGlass});
    box(cab,0,van?8.2f:7.25f,w-.5f,7,.52f,body);
    box(cab-1,0,4.4f,.62f,7.45f,2.9f,body);
    if(van) {
        box(-4.5f,0,4.4f,16,8.23f,6.6f,rails);
        box(-4.45f,0,6,15.98f,8.34f,1.5f,{0x18685e,Paint});
    }
    for(float i:{-1.f,1.f}) {
        box(span*.5f,i*2.7f,2.65f,.4f,1.7f,1,{0xffedc4,Bulb});
        box(-span*.5f,i*2.7f,2.68f,.36f,1.67f,1.3f,{0xc92d19,Bulb});
        for(float j:{-1.f,1.f}) {
            float a=j*span*.33f;
            tube({a,i*3.41f,1.85f},{a,i*4.21f,1.85f},1.86f,{0x202328,Asphalt},9);
            tube({a,i*4.21f,1.85f},{a,i*4.28f,1.85f},1.05f,rails,7);
        }
    }
}
void Builder::road(float x,float y,float z,float length,float angle) {
    Group local(pose,{x,y,z},angle);
    if(map.where==Place::City && map.cityStyle==MapView::LakeTown) {
        box(0,0,0,length,54,0,{0xad9e85,Stone});
        for(float side:{-1.f,1.f}) box(0,side*24,.045f,length,3,0,{0x867864,Stone});
        return;
    }
    box(0,0,0,length,54,0,roadbed);
    for(float i:{-1.f,1.f}) {
        box(0,i*25,.045f,length,.67f,0,line);
        box(0,i*.76f,.045f,length,.47f,0,0xd6a54b);
        for(float k=-length/2+18;k<length/2;k+=26)
            box(k,i*12.3f,.04f,12,.42f,0,line);
    }
}
void Builder::streetlife() {
    const bool urban=map.where==Place::City;
    const float offset=urban?164.f:265.f;
    // On the harbour side only the avenue at x=470 reaches a bridge.
    // Arrange the two streams half a vehicle interval apart at the junction.
    const float bridge=urban?470.f:offset;
    const int count=urban && map.cityStyle==MapView::LakeTown?0:activity*3+1;
    seed=449;
    for(int side=0;side<2;++side) for(int dir:{-1,1}) {
        for(int i=0;i<count;++i) {
            const int lane=1+i%2;
            // IDs also encode a stable travel phase. The shader evaluates
            // absolute animation time for current and previous motion vectors.
            const int phase=128+int(std::round(dir*(side?offset:bridge)*256/1650))-i*36-side*18;
            tag=uint((side*2+(dir>0?1:0)+1)<<8)|uint(phase&255)<<16;
            float crossLane=(side?bridge:offset)+(side?-dir:dir)*(lane==1?6:18);
            const float angle=(dir>0?0.f:pi)+side*pi/2;
            car(side?crossLane:0,side?0:crossLane,side&&urban?.35f:.22f,angle,i%5==0);
        }
        for(int i=0;i<activity*2;++i) {
            tag=uint((side*2+(dir>0?1:0)+5)<<8)|uint((i*67+dir*33+side*21+121)&255)<<16;
            const float crossLane=offset+dir*30.5f;
            person(side?crossLane:0,side?(urban?-38.f:0.f):crossLane,1.85f,.94f);
        }
    }
    tag=0;
}

// A three metre storey occupies about 15 model units outside. Curtain walls
// have recessed panes, structural columns and an independently shaded reveal.
void Builder::tower(float x,float y,float z,float w,float d,int floors,int style,bool hero) {
    Group base(pose,{x,y,z});
    const bool historic=map.where==Place::City && !hero && map.era<MapView::Industrial;
    if(map.where==Place::City && !hero && map.era!=MapView::Modern) {
        floors=std::min(floors,3+int(map.era)*2);
        if(historic) style=style%3==0?4:style%3==1?1:5;
    }
    const float step=16.f,roof=floors*step;
    const Palette wall[]={limestone,{0xbe714d,Brick},{0x9eaaa9,Concrete},{0x465462,Steel},
                          {0xe6dcc6,Stone},{0xa5886e,Stone}};
    const Palette clad=wall[style%6];
    const bool modern=style==0 || style==3;
    const bool signature=hero && (map.where==Place::Campus || (map.where==Place::City && tag==1));
    const bool hq=signature && style==0;
    const bool bank=signature && style==4;
    const bool market=signature && style==1;
    const Palette frame=modern?Palette{0xbbbaa9,Steel}:clad;
    box(0,0,0,w,d,roof,clad);
    box(0,0,roof,w+3,d+3,1.4f,{0x817d72,Concrete});
    box(0,0,roof+1.4f,w-3,d-3,.36f,{0x808486,Slate});
    for(int side=0;side<4;++side) {
        Group local(pose,{0,0,0},side*pi/2);
        const float length=side%2?d:w,outer=(side%2?w:d)*.5f;
        box(0,outer-.2f,roof+1.4f,length+2,1.8f,2.45f,frame);
        if((side==1 || side==2) && !hero && lod<3) continue;
        const int bays=std::max(3,int(length/(modern?12:15)));
        const float wide=(length-4)/bays;
        for(int i=0;i<floors;++i) {
            const float level=i*step;
            box(0,outer+.72f,level+step-1.4f,length+2,2.45f,1.3f,frame);
            if(modern || !hero) {
                box(0,outer+.5f,level+1,length-2,1.26f,step-3.1f,
                    {modern?0x40616bu:0x324451u,Glass});
            }
            if(!hero && (lod<3 || side==1 || side==2)) continue;
            for(int j=0;j<bays;++j) {
                const float u=(j+.5f-bays*.5f)*wide;
                if(!modern) {
                    box(u,outer+.35f,level+3.8f,wide*.65f,.88f,9.72f,{0x263939,Glass});
                    box(u,outer+1,level+3.2f,wide*.78f,2,1,limestone);
                }
                if(detail || !modern) box(u,outer+1.21f,level+3.6f,.36f,.48f,10.4f,iron);
                if(detail>=2 && random()<.32f)
                    box(u,outer+1.29f,level+11.15f,wide*.57f,.41f,1.43f,{0xa99f82,Fabric});
            }
        }
        for(int j=0;j<=bays;++j) {
            const float u=(j-bays*.5f)*wide;
            if(modern || !hero) box(u,outer+1.6f,0,modern?1.08f:3.15f,2,roof,frame);
        }
        if(hq) {
            // A recessed double-height lobby with bronze fins and a three-
            // dimensional enamel monogram visible from both public streets.
            for(int n:{-1,1}) {
                box(n*(length*.5f-3),outer+2.2f,0,3.2f,3.9f,roof+3,bronze);
                box(n*(length*.5f-6),outer+2.12f,17,1.4f,2.95f,roof-17,iron);
            }
            box(0,outer+2.2f,roof-2,length+3,2.8f,3.8f,slate);
            box(0,outer+3.5f,roof+.7f,length+4,.92f,.95f,bronze);
            if(side==0 || side==3) {
                const float f=outer+4.5f;
                box(0,f-1.62f,roof-24,31.5f,3.25f,25,slate);
                for(float sign:{-1.f,1.f}) {
                    const V3 corner{sign*10.4f,f,roof-4.4f};
                    tube(corner,{sign*10.4f,f,roof-18.5f},1.21f,lit,6);
                    tube(corner,{0,f,roof-14.5f},1.2f,lit,6);
                }
                box(0,f,roof-21,22.4f,1.64f,1.2f,bronze);
                oval(0,f,roof-5.3f,2.65f,1.13f,2.65f,lit,3,4);
            }
        }
        if(bank) {
            // Limestone columns, a verdigris roof and a small public clock.
            box(0,outer+3,0,length+9,9,3,limestone);
            box(0,outer+3,roof-6,length+9,10,4,limestone);
            box(0,outer+3,roof-2,length+11,12,1.45f,bronze);
            if(side==0 || side==3) {
                for(float offset:{-1.f,1.f}) for(int j=0;j<3;++j) {
                    const float q=(.41f*length-j*11.f)*offset;
                    box(q,outer+5,3,7,7,3,limestone);
                    tube({q,outer+5,6},{q,outer+5,roof-9},2.82f,limestone,10,.85f);
                    box(q,outer+5,roof-9,7.3f,7.3f,3,limestone);
                }
                if(side==0) {
                    float f=outer+7,h=roof-19;
                    box(0,outer+3.3f,23,26,5,roof-29,limestone);
                    tube({0,f-1.25f,h},{0,f,h},10.13f,bronze,24);
                    tube({0,f,h},{0,f+.63f,h},8.5f,slate,24);
                    for(int n=0;n<12;++n) {
                        const float a=n*pi/6;
                        box(std::sin(a)*7.24f,f+.64f,h+std::cos(a)*7.24f-.5f,1,.51f,1,lit);
                    }
                    tube({0,f+1,h},{4.6f,f+1,h+2.87f},.65f,lit,6);
                    tube({0,f+1,h},{-3.76f,f+1,h+3.5f},.71f,lit,6);
                }
            }
            // Four mitred hips meet the roof lantern.
            const float a=length*.5f+5.5f,b=outer+5.5f,r=31;
            face({-a,b,roof},{-a+r,b-r,roof+14},{a-r,b-r,roof+14},{a,b,roof},copper);
            for(int n=-5;n<=5;++n) {
                const float u=n*.184f;
                tube({u*a,b,roof+.09f},{u*(a-r),b-r,roof+14.09f},.52f,iron,4);
            }
            tube({-a,b,roof},{-a+r,b-r,roof+14},.81f,bronze,5);
        }
        if(market) {
            box(0,outer+1.2f,roof-4,length+5,4,4,limestone);
            box(0,outer+1.3f,roof-6,length+4,3,2,iron);
            for(int k=-3;k<=3;++k) {
                box(k*length*.139f,outer+1.65f,roof,4.5f,4.5f,5,limestone);
                box(k*length*.139f,outer+1.65f,roof+5,5.2f,5.2f,.92f,slate);
            }
            if(side==3) {
                for(int j=0;j<6;++j) {
                    float q=(j-2.5f)*14.6f;
                    box(q,outer+2.66f,1,13.55f,1,11,{0x315a55,Glass});
                    box(q,outer+5,12,14.6f,7.76f,1.71f,j%2?0x235948:0xe1c899);
                    box(q,outer+8.77f,10.8f,14.6f,.66f,1.74f,j%2?0x235948:0xe1c899);
                }
            }
        }
        if(hq && (side==0 || side==3)) {
            // Double-height vestibule. Framed glazing, a pair of pull
            // handles and a glazed cantilever all reflect the plaza.
            box(0,outer+2.64f,.61f,48,1.14f,27.39f,{0x173c49,Glass});
            for(int i=-3;i<=3;++i) {
                box(i*8.f,outer+3.3f,.6f,.91f,1.22f,27.4f,bronze);
                if(i) box(i*8.f,outer+4,1.4f,.41f,.47f,23.25f,iron);
            }
            for(int i:{-1,1}) {
                tube({i*1.4f,outer+4.3f,4.2f},{i*1.4f,outer+4.3f,9.5f},.39f,bronze,8);
                box(i*15.f,outer+14,.4f,1.36f,1.36f,14.6f,bronze);
                tube({i*18.f,outer+3.5f,24},{i*18.f,outer+15,15.5f},.4f,iron,6);
                box(i*15.f,outer+12,.62f,2.8f,6.3f,.73f,slate);
                box(i*17.f,outer+5.1f,15.67f,4,3.9f,10,bronze);
            }
            box(0,outer+3,27.85f,49,2.57f,1.2f,bronze);
            box(0,outer+9,14.5f,42,13,.84f,{0x275256,TintedGlass});
            box(0,outer+15.3f,14.47f,42,.87f,1.11f,bronze);
            for(int i=-2;i<=2;++i) {
                box(i*9.6f,outer+9,15.35f,.68f,13,.58f,iron);
                box(i*9.6f,outer+9,14.08f,.74f,13,.41f,lit);
            }
            for(int i=0;i<3;++i)
                box(0,outer+6.f+i*4,0,36+i*3.f,8,1.2f-.36f*i,{0xcdc8b3,Marble});
            fixture({0,outer+11,13.52f},43,{1.94f,1.15f,.53f,0});
        } else if(hero && side==0) {
            box(0,outer+1.65f,0,20,1.6f,13,{0x354551,Glass});
            for(float i:{-1.f,1.f}) {
                box(i*11,outer+7,0,1,1,14,iron);
                box(i*.57f,outer+2.58f,0,.53f,.71f,13,rails);
            }
            box(0,outer+4.4f,13,30,10.4f,1.25f,iron);
            box(0,outer+4.4f,12.75f,29,9,.31f,lit);
            box(0,outer+4,0,28,8,.65f,limestone);
            box(0,outer+8.5f,0,31,3,.37f,limestone);
        }
    }
    if(historic) {
        // Old merchant blocks have a hipped roof and paired flues.
        const Palette tile=style==1?slate:Palette{0x974833,Brick};
        const float a=w*.5f+3,b=d*.5f+3,hip=std::min(a,b)*.61f;
        const float low=roof+4,high=low+hip*.58f;
        for(int j=0;j<4;++j) {
            Group side(pose,{},j*pi/2);
            float s=j%2?b:a,t=j%2?a:b;
            face({-s,t,low},{-s+hip,t-hip,high},{s-hip,t-hip,high},{s,t,low},tile);
            tube({-s,t,low},{-s+hip,t-hip,high},.74f,iron,4);
            box(0,t,roof+2,s*2,2,2,clad);
        }
        box(0,0,high-.12f,2*(a-hip),2*(b-hip),.24f,tile);
        for(float sign:{-1.f,1.f}) {
            box(sign*w*.27f,0,low,6,8,high+7-low,clad);
            box(sign*w*.27f,0,high+7,7,9,1.5f,iron);
        }
        return;
    }
    if(bank) {
        box(0,0,roof+12,w-51,d-51,3.21f,iron);
        box(0,0,roof+15.21f,w-55,d-55,.58f,{0x557281,Glass});
        for(int n=-2;n<=2;++n) {
            box(n*8.f,0,roof+15.8f,.95f,d-55,.62f,rails);
            box(0,n*8.f,roof+15.8f,w-55,.95f,.62f,rails);
        }
        return;
    }
    if(market) {
        // A planted roof with a pergola and café tables.
        box(0,0,roof+1.76f,w-8,d-7,.61f,{0x74804c,Grass});
        box(1,0,roof+2.37f,w-18,46,.75f,timber);
        for(int k=-1;k<=1;++k) for(int l:{-1,1}) {
            box(k*42.f,l*33.f,roof+2.37f,36,9,3,limestone);
            for(int t=-1;t<=1;++t) tree(k*42.f+t*11,l*33.f,roof+5.37f,16,true);
        }
        for(float a:{-1.f,1.f}) for(float b:{-1.f,1.f})
            box(-32+a*22,b*16,roof+3,1.25f,1.25f,15.6f,iron);
        for(int k=0;k<13;++k) box(-56.f+4*k,0,roof+18.6f,2.35f,38,1.5f,timber);
        for(int i=0;i<3;++i) {
            float u=-32.f+i*36;
            tube({u,0,roof+3.1f},{u,0,roof+7.35f},.92f,iron);
            tube({u,0,roof+7.35f},{u,0,roof+8.13f},7.45f,limestone,12);
            for(float sign:{-1.f,1.f}) bench(u,sign*10.7f,roof+3.12f);
            if(i) {
                tube({u,0,roof+8.13f},{u,0,roof+22},.5f,rails);
                tube({u,0,roof+18.2f},{u,0,roof+22},13,{i==1?0xe2b068u:0x246655u,Fabric},10,.13f);
            }
        }
        return;
    }
    if(hq) {
        box(0,0,roof+1.76f,w-10,d-10,1.62f,slate);
        box(-21,-21,roof+3.38f,54,51,13,{0x254452,Glass});
        box(-21,-21,roof+16.38f,58,55,2.1f,bronze);
        box(-21,-21,roof+18.48f,53,50,1.42f,slate);
        for(int j=-3;j<=3;++j) {
            box(-21+j*8.f,4.67f,roof+3.38f,1,1,13,rails);
            box(6.25f,-21+j*8.f,roof+3.38f,1,1,13,rails);
        }
        for(int j=0;j<3;++j) {
            const float u=19.f+j*10;
            tube({u,1,roof+3.38f},{u,1,roof+9},4.56f,rails,14);
            tube({u,1,roof+9},{u,1,roof+10},3.93f,iron,14);
            box(u,-28,roof+3.38f,9,36,1.88f,{0x224266,Glass});
            for(int t=-3;t<=3;++t) box(u,-28+t*5.f,roof+5.26f,9,.32f,.21f,rails);
        }
        tube({-12,-18,roof+19},{-12,-18,roof+43},.86f,rails,7,.45f);
        oval(-12,-18,roof+43,.92f,.92f,.85f,{0xff4728,Bulb},3,6);
        for(int n=-2;n<=2;++n) {
            box(n*17.f,32,roof+3.38f,16.67f,21,2,limestone);
            tree(n*17.f,32,roof+5.38f,20,true);
        }
        return;
    }
    box(-w*.22f,-d*.21f,roof+1.75f,w*.33f,d*.27f,8,frame);
    box(-w*.22f,-d*.21f,roof+9.75f,w*.34f,d*.28f,.68f,rails);
    if(!hero && lod<2) return;
    for(int i=0;i<(hero?3:1);++i) {
        float u=w*.26f,v=(i-1)*d*.21f;
        box(u,v,roof+1.75f,12,11,4.15f,rails);
        tube({u,v,roof+5.9f},{u,v,roof+6.4f},4.22f,iron,12);
        if(detail && hero) for(int j=-2;j<=2;++j) box(u,v+j*1.25f,roof+6.4f,8,.29f,.16f,rails);
    }
    if(hero) {
        for(int i=0;i<3;++i) {
            const float u=-w*.32f+12*i;
            box(u,d*.251f,roof+1.74f,11,18,.9f,iron);
            box(u,d*.251f,roof+2.65f,10.4f,17.4f,.3f,{0x2e4760,Glass});
            if(detail) for(int j=0;j<4;++j) box(u,d*.251f+j*4-6,roof+2.95f,10.5f,.25f,.05f,rails);
        }
        tube({-w*.31f,-d*.21f,roof},{-w*.31f,-d*.21f,roof+23},.54f,rails,7,.49f);
        oval(-w*.31f,-d*.21f,roof+23,.66f,.66f,.64f,{0xff4022,Bulb},3,5);
    }
}
void Builder::factory(float x,float y,float z) {
    Group base(pose,{x,y,z});
    box(0,0,0,123,122,46,{0xb76443,Brick});
    for(int k=0;k<3;++k) {
        float v=(k-1)*40.f;
        const Palette metal{0x98a4a3,Steel};
        face({-62,v-20,46},{62,v-20,46},{62,v+11,60},{-62,v+11,60},metal);
        face({-62,v+11,60},{62,v+11,60},{62,v+20,46},{-62,v+20,46},{0x417184,Glass});
        for(float sign:{-1.f,1.f}) {
            const float u=sign*61.5f;
            face({u,v-20,46},{u,v+20,46},{u,v+11,60},{u,v+10,59.55f},limestone);
        }
        for(int j=-5;j<=5;++j)
            tube({j*11.f,v+10.96f,60.33f},{j*11.f,v+20,46},.55f,rails,4);
        box(0,v+11,59.96f,126,1.1f,1,rails);
    }
    for(int j=0;j<8;++j) {
        const float v=(j-3.5f)*15;
        for(int level=0;level<2;++level) {
            box(61.8f,v,9+level*19.f,1,12.7f,10,{0x385365,Glass});
            box(62,v,8+level*19.f,2,13,1,rails);
            box(62.4f,v,9+level*19.f,.56f,.65f,10,iron);
        }
        box(v,61.2f,31,12.75f,1,10,{0x364e58,Glass});
    }
    for(int bay=-1;bay<=1;++bay) {
        float u=bay*34.f;
        box(u,61.8f,0,25,2.5f,24,iron);
        box(u,63,0,21,1,21,{0x838f93,Steel});
        for(int k=1;k<=6;++k) box(u,63.6f,3.f*k,21,.38f,.42f,rails);
        box(u,64,20.5f,25,8,1.61f,iron);
        for(int i:{-1,1}) box(u+i*12,68,0,1.2f,1.2f,5,0xe4ac35);
    }
    for(int k=0;k<2;++k) {
        float u=-54+k*11.f;
        tube({u,-51,44},{u,-51,80},4.45f,iron,12,.79f);
        for(int j=0;j<2;++j) tube({u,-51,72+j*5.f},{u,-51,74+j*5.f},3.84f,rails,12);
    }
}

void Builder::campus() {
    box(0,0,-2,4300,4300,0,{0x688463,Grass});
    for(int sign:{-1,1}) {
        road(0,sign*265.f,0,2400,0);
        road(sign*265.f,0,.08f,2400,pi/2);
    }
    // The avenue goes through the whole plate. Both edges continue beyond
    // the default camera so a wide or narrow window never exposes a void.
    box(0,0,-1,475,475,2.5f,curb);
    box(0,0,1.5f,461,461,.08f,{0x708151,Grass});
    box(0,0,1.59f,475,63,.21f,{0xd6cbb4,Tile});
    box(0,0,1.6f,59,475,.19f,{0xc7bda9,Tile});
    if(detail>=2) for(int i=0;i<4;++i) {
        Group strip(pose,{},i*pi/2);
        for(float sign:{-1.f,1.f}) {
            box(124,sign*29,1.81f,186,1.66f,.1f,iron);
            box(124,sign*27.96f,1.82f,186,.38f,.16f,bronze);
            for(int n=0;n<7;++n) {
                box(40+n*27.f,sign*29,1.93f,4.71f,1.28f,.12f,rails);
                box(40+n*27.f,sign*29,2.05f,3.89f,.69f,.17f,lit);
            }
        }
    }
    for(int i:{-1,1}) for(int j:{-1,1}) crossings(i*265.f,j*265.f,.18f,true);
    for(int i=0;i<4;++i) {
        const auto& lot=iso::campusLots[i];
        const float x=lot.u+lot.w*.5f,y=lot.v+lot.h*.5f;
        box(x,y,1.59f,lot.w+38,lot.h+33,.83f,{0xc4bda9,Tile});
        box(x,y,2.42f,lot.w+6,lot.h+6,1.22f,limestone);
        tag=i+1;
        if(i==2) factory(x,y,3.64f);
        else tower(x,y,3.64f,lot.w-3,lot.h-3,
                i==0?8+std::min(2,(map.sites-1)/2):4,i==3?4:i,true);
        tag=0;
        if(i!=2) {
            if(i==1) {
                for(int k=0;k<5;++k) {
                    box(x-49+k*22.f,y+lot.h*.5f+4,14,19,9,1.4f,{0x245c4e,Fabric});
                    for(int l=0;l<4;++l)
                        box(x-56+k*22.f+l*4.5f,y+lot.h*.5f+4,15.4f,1.73f,9,.17f,{0xf3e4c5,Fabric});
                }
            }
            for(int j:{-1,1}) {
                float x1=x+j*lot.w*.34f,y1=y+lot.h*.5f+10;
                box(x1,y1,2.42f,17,8,2.7f,limestone);
                for(int n=-1;n<=1;++n) tree(x1+n*5.f,y1,5.12f,10,true);
                if(detail) person(x1+j*10.f,y1,2.42f,.97f);
            }
        } else {
            car(x+34,y+82,1.63f,pi/2,true);
            stack(x-32,y+69,2.43f,map.signedOrder?8:3);
        }
        if(detail) tree(x-lot.w*.5f-10,y-lot.h*.28f,2.42f,38);
    }
    // Curved fountain basin and a brass open arch identify the main square.
    {
    Group plaza(pose,{-18,-18,0});
    tube({0,0,1.8f},{0,0,4.93f},23,limestone,32);
    tube({0,0,4.93f},{0,0,5.09f},21,{0x307e85,Water},32);
    tube({0,0,5.1f},{0,0,7.2f},8.3f,iron,16);
    for(int i=0;i<18;++i) {
        auto p=[](float t){return V3{std::cos(t)*6,-std::cos(t)*6,16.5f+std::sin(t)*10};};
        tube(p(i*pi/9),p((i+1)*pi/9),1.55f,{0xbc8c40,Steel},6);
    }
    for(int i=0;i<12;++i) {
        const float x=std::cos(i*pi/6),y=std::sin(i*pi/6);
        tube({x*17,y*17,5.1f},{x*13,y*13,11},.61f,{0xa1d2d6,Water},5,.5f);
        tube({x*13,y*13,11},{x*8,y*8,5.1f},.4f,{0xb6e9ef,Water},5);
    }
    }
    for(int j=0;j<4;++j) {
        Group local(pose,{},j*pi/2);
        for(int i=0;i<3;++i) {
            float x=60.f+i*51;
            box(x,-24,1.8f,24,11,1.6f,limestone);
            tree(x,-24,3.4f,vary(23,32));bench(x,-16,1.82f);
            if(activity) person(x+4,-10,1.82f);
        }
        lamp(40,25,1.81f,20);
    }
}

}} // namespace gui::gfx
