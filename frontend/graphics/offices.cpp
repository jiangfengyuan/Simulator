#include "model.hpp"

namespace gui { namespace gfx {
namespace {
const Palette legs{0x383d3e,Steel},brass{0xb58a4b,Steel},oak{0xb77746,Wood},walnut{0x72452f,Wood},
     leather{0x805341,Fabric},sheet{0xfff9ea,Paper},white{0xe6e3d5,Steel},felt{0x315b4c,Fabric},
     casing{0xe1d4ba,Stone}, lampShade{0xffdfa1,Bulb};
}

// A broad-leaved ficus, built at room scale. Indoor greenery keeps its
// colour through the winter and the pot rests on the actual work surface.
void Builder::houseplant(float x,float y,float z,float scale) {
    Group origin(pose,{x,y,z},vary(-pi,pi),scale);
    const Palette glaze{0xe0d7c2,Stone},soil{0x473329,Concrete};
    tube({0,0,0},{0,0,1.4f},6.9f,brass,16);
    tube({0,0,1.4f},{0,0,13.8f},6.6f,glaze,16,1.26f);
    tube({0,0,12.35f},{0,0,13.55f},8.5f,glaze,16);
    tube({0,0,13.8f},{0,0,13.9f},7.21f,soil,16);
    for(int j=0;j<(vegetation==3?17:vegetation==2?12:7);++j) {
        Group turn(pose,{},j*2.39996f);
        float a=j/17.f;
        const V3 start{1+a,0,13.86f},mid{5-2*a,0,19+20*a},stem{8-4*a,0,22+20*a};
        const V3 tip=stem+V3{9-4*a,0,-4+8*a};
        const V3 rib=stem+(tip-stem)*.5f+V3{0,0,3.25f};
        const Palette leaf{choose({0x114734,0x235c43,0x336743,0x507839,0x426c36}),Leaves};
        tube(start,mid,.31f,{0x58462b,Wood},5,.72f);
        tube(mid,stem,.235f,{0x4c7131,Leaves},5,.66f);
        for(float sign:{-1.f,1.f}) {
            const V3 edge=rib+V3{-.4f,sign*3.34f,-1.18f};
            const V3 shoulder=stem+(edge-stem)*.55f+V3{-.52f,sign*.35f,.72f};
            const V3 end=edge+(tip-edge)*.55f+V3{.3f,sign*.58f,.71f};
            face(stem,shoulder,edge,rib,leaf);
            face(rib,edge,end,tip,leaf);
            // Thin two-sided leaves have well-defined normals on both faces.
            face(rib,edge,shoulder,stem,leaf);
            face(tip,end,edge,rib,leaf);
        }
        if(detail>=2) tube(stem,rib,.091f,{0x82955c,Leaves},4,.4f);
    }
}
void Builder::chair(float x,float y,float z,float angle) {
    Group t(pose,{x,y,z},angle);
    tube({0,0,.9f},{0,0,10},.94f,legs,7);
    for(int i=0;i<5;++i) {
        Group foot(pose,{},i*2*pi/5);
        box(3.5f,0,1.4f,7,.83f,.92f,legs);
        oval(6.5f,0,1,1.05f,.8f,1,legs,3,5);
    }
    oval(0,0,10.3f,7,6.85f,1.86f,leather,4,9);
    box(0,5,10,11,2.1f,14,leather);
    oval(0,5,23,5.8f,1.16f,3.2f,leather,4,7);
    for(float i:{-1.f,1.f}) {
        box(i*6,1,10,.8f,1.4f,6,legs);
        box(i*6,0,16,1.5f,7,.82f,legs);
    }
}
void Builder::monitor(float x,float y,float z,float size) {
    Group unit(pose,{x,y,z},0,size);
    if(map.where!=Place::Building) fixture({0,2.69f,11.8f},33,{.095f,.32f,.45f,2});
    box(0,0,0,11,6,.56f,legs);box(0,-.3f,.55f,2.3f,1.6f,8,legs);
    box(0,1,4,26,1.3f,15,legs);box(0,1.7f,5,24.3f,.24f,13,{0x244859,Screen});
    box(-10,1.92f,5,3.9f,.09f,12.9f,{0x182c38,Screen});
    for(int i=0;i<6;++i) {
        if(map.where==Place::Desk) {
            if(i<map.balanceCount) {
                const int amount=map.balance[i];
                box(-6.2f+i*1.76f,1.95f,6,1.24f,.11f,std::max(.08f,std::abs(amount)*.074f),
                    {amount<0?0xce7151u:0x63b8aeu,Screen});
            }
            if(!i) for(int k=0;k<3;++k) box(-1.6f,1.89f,8+3.f*k,10.5f,.05f,.051f,{0x477180,Screen});
            box(-10,1.97f,6+i*1.87f,2.92f,.12f,.44f,{i==5?0xd0ae7bu:0x43717du,Screen});
        } else {
            float level=2+std::sin(1.8f*i)*1.3f+i*.72f;
            box(-6.2f+i*1.76f,1.95f,6,1.24f,.11f,level,{0x63b8ae,Screen});
        }
        box(7.8f,1.95f,6+i*1.58f,5.2f,.12f,.57f,{i%2?0x87a6a7u:0xd7b785u,Screen});
    }
    box(0,8,0,16,5,.62f,legs);
    if(detail) for(int k=0;k<4;++k) for(int col=-7;col<=7;++col) {
        if(k==3 && std::abs(col)<3 && col) continue;
        box(float(col),6.35f+1.09f*k,.62f,k==3&&!col?4.94f:.89f,.89f,.17f,{0x858a82,Steel});
        if(map.where==Place::Desk) box(float(col),6.26f+1.09f*k,.8f,.24f,.1f,.02f,sheet);
    }
    oval(11,7,.6f,1.41f,2,.85f,legs,3,6);
    if(detail) {
        tube({0,-1,8},{4,-3,4},.18f,legs,4);
        tube({4,-3,4},{10,-4,.1f},.18f,legs,4);
    }
}
void Builder::stack(float x,float y,float z,int count,float scale) {
    Group local(pose,{x,y,z},0,scale);
    for(int k=0;k<3;++k) box(-7+k*7.f,0,0,2,17,1.1f,walnut);
    for(int k=0;k<5;++k) box(0,-7+k*3.5f,1,18,3,.54f,oak);
    for(int k=0;k<count;++k) {
        float u=k%2?4.2f:-4.2f,v=k%4<2?-3.9f:3.9f,t=1.54f+int(k/4)*7.f;
        box(u,v,t,8.16f,7.53f,6.96f,{k%3?0xbd8749u:0xd59f65u,Paper});
        box(u,v,t+6.97f,1.28f,7.55f,0,0xedc893);
        box(u,v+3.8f,t+2,4,.11f,2.95f,sheet);
    }
}

// The green enamel lamp has the same joints and emitter in the room
// and the closeup. Keep the cord, tension spring and vents for the desk.
void Builder::readingLamp(V3 anchor,float angle,float scale) {
    Group base(pose,anchor,angle,scale);
    const bool close=map.where==Place::Desk;
    const int rim=close?40:detail>=3?18:12,rounds=close?20:8;
    const Palette enamel{0x126049,Enamel},bakelite{0x222622,Enamel};
    tube({0,0,0},{0,0,1.27f},19,bakelite,rim);
    tube({0,0,1.27f},{0,0,2.8f},18.82f,brass,rim,.96f);
    tube({0,0,2.8f},{0,0,6},18,enamel,rim,.81f);
    tube({0,0,6},{0,0,9},6,brass,rounds,.82f);
    tube({7,6,6},{7,6,7.9f},2.1f,legs,rounds);
    tube({7,6,7.9f},{7,6,9.9f},1.67f,lampShade,12);
    V3 ankle{0,0,10},elbow{-11,-11,51},fork{-26,36,74};
    for(const auto& joint:{ankle,elbow,fork}) {
        tube(joint-V3{3.9f,0,0},joint+V3{3.9f,0,0},4.4f,enamel,rounds);
        tube(joint+V3{3.9f,0,0},joint+V3{4.6f,0,0},3.12f,brass,rounds);
        tube(joint+V3{4.6f,0,0},joint+V3{4.98f,0,0},1.5f,legs,rounds);
    }
    for(float sign:{-1.f,1.f}) {
        const V3 shift{sign*2.28f,0,0};
        tube(ankle+shift,elbow+shift,1.1f,brass,10);
        tube(elbow+shift,fork+shift,1.16f,brass,10);
    }
    if(close && detail) {
        tube(ankle,elbow,.57f,bakelite);
        tube(elbow,fork,.57f,bakelite);
        for(int n=0;n<13;++n) {
            V3 p=ankle+(elbow-ankle)*(.19f+n*.024f);
            tube(p,p+(elbow-ankle)*.012f,1.48f,legs,9);
        }
        tube({0,0,.9f},{-35,-29,.9f},.75f,bakelite,8);
        tube({-35,-29,.9f},{-111,-31,.9f},.75f,bakelite,8);
        tube({-111,-31,.9f},{-184,-84,.9f},.75f,bakelite,8);
    }
    Group head(pose,{-26,36,53});
    tube({0,0,0},{0,0,2.3f},20.6f,lampShade,rim);
    oval(0,0,.24f,13,13,3.28f,lampShade,close?7:4,close?28:10);
    tube({0,0,2.29f},{0,0,3.6f},21.2f,brass,rim);
    tube({0,0,3.6f},{0,0,14.52f},21,enamel,rim,.54f);
    tube({0,0,14.52f},{0,0,15.82f},11.6f,brass,rim,.96f);
    tube({0,0,15.82f},{0,0,18.72f},10.91f,enamel,rim,.65f);
    tube({0,0,18.72f},{0,0,19.27f},6.75f,brass,rim);
    if(close && detail>=2) for(int k=0;k<18;++k) {
        Group vent(pose,{},k*pi/9);
        tube({9.87f,0,16.42f},{8,0,18.02f},.48f,bakelite,5);
    }
    fixture({0,0,-4.2f},180,{1.47f,.8f,.335f,1});
}

void Builder::lounge() {
    // Reading light on a bent brass standard. Keep the emitter below the
    // shade and outside the stem so a ray can actually reach the book.
    {
        Group lamp(pose,{-41,64,.66f},-.54f);
        const int sides=detail>1?24:12;
        tube({0,0,0},{0,0,1.2f},7.1f,legs,sides,.96f);
        tube({0,0,1.2f},{0,0,1.75f},6.52f,brass,sides,.92f);
        tube({0,0,1.75f},{0,0,15.7f},1.29f,walnut,8,.84f);
        tube({0,0,15.7f},{0,0,40.2f},.74f,brass,8);
        tube({0,0,40},{4,0,45},.74f,brass,8);
        tube({4,0,45},{17,0,45},.74f,brass,8);
        tube({17,0,45},{17,0,41},.85f,brass,8);
        tube({17,0,32},{17,0,41.3f},8.9f,{0xf5bf75,Bulb},sides,.69f);
        tube({17,0,41.3f},{17,0,41.98f},6.32f,brass,sides);
        tube({17,0,31.86f},{17,0,32.39f},9.04f,brass,sides);
        fixture({17,0,31.14f},83,{1.23f,.683f,.296f,1});
    }
    // Nesting tables with a honed stone top, smoked glass and splayed legs.
    for(int i=0;i<2;++i) {
        Group centre(pose,i?V3{29,49,.66f}:V3{14,51,.66f},i?.6f:0.f);
        const float height=i?6.6f:9.4f,r=i?6.6f:10.2f;
        const int edges=detail>=2?24:14;
        for(int j=0;j<3;++j) {
            Group leg(pose,{},2*j*pi/3+.28f);
            tube({r*.82f,0,0},{r*.66f,0,height},.48f,brass,6,.85f);
            tube({0,0,1.7f},{r*.78f,0,1.7f},.24f,brass,5);
        }
        tube({0,0,height-.84f},{0,0,height},r,brass,edges);
        tube({0,0,height},{0,0,height+.49f},r*.966f,i?Palette{0x345249,TintedGlass}:
             Palette{0xded5bf,Marble},edges);
        if(!detail) continue;
        if(i) {
            tube({0,0,height+.5f},{0,0,height+1},2.65f,oak,12);
            tube({0,0,height+1},{0,0,height+3.9f},1.74f,sheet,12,1.2f);
            tube({0,0,height+3.9f},{0,0,height+4},1.71f,walnut,12);
        } else {
            Group journal(pose,{-1,0,height+.51f},-.32f);
            box(.4f,-.35f,0,8,10,.44f,leather);
            box(0,0,.46f,7.4f,9.7f,.74f,sheet);
            box(0,0,1.22f,7.9f,10,.2f,felt);
            box(-2.92f,0,1.45f,.35f,9.6f,.08f,brass);
            box(.77f,-2.7f,1.45f,3.82f,.77f,.09f,brass);
        }
    }
    // Leather piping, back cushions and short wooden feet. The near side
    // remains below the interaction line of sight to both workstations.
    for(int j=-1;j<=1;++j) {
        const float u=10+j*22.f;
        box(u,77.6f,12.4f,21.6f,3,9.9f,{0xa37356,Fabric});
        box(u,83.55f,10,21.52f,.42f,11.2f,{0x8c5843,Fabric});
    }
    box(10,83.6f,8,70,.55f,.81f,walnut);
    for(float side:{-1.f,1.f}) {
        for(float y:{65.5f,80.5f}) box(10+side*32,y,.65f,2.2f,2.2f,2.1f,walnut);
        oval(10+side*26.7f,74.7f,16.5f,5.4f,3.5f,5.2f,side<0?felt:Palette{0xc49750,Fabric},5,10);
    }
    if(!detail) return;
    // Low credenza below the side windows, with brass pulls and a book
    // collection. Leave the adjoining wall clear of the chart and clock.
    box(-84,-43,.69f,16,54,11.1f,walnut);
    box(-84,-43,11.8f,17.2f,55,1.35f,{0xd0b796,Marble});
    for(int i=-1;i<=1;++i) {
        const float v=-43+i*17.5f;
        box(-75.54f,v,1.5f,1,16.6f,9.41f,oak);
        box(-74.81f,v,7.77f,.7f,5.3f,.7f,brass);
    }
    for(int j=0;j<6;++j) {
        const float v=j*2.1f-39;
        box(-83,v,13.2f,8,1.88f,8.7f+(j%3),j%2?leather:felt);
        box(-78.95f,v,15.8f,.19f,1.67f,.67f,brass);
    }
    houseplant(-83,-57,13.2f,.44f);
    // Ivory dial and brass surround above the wood panelling.
    const V3 dial{-91.6f,-5,44};
    tube(dial-V3{2.3f,0,0},dial,8.14f,brass,24);
    tube(dial,dial+V3{.27f,0,0},7.36f,{0xfff4d7,Dial},24);
    for(int j=0;j<12;++j) {
        const V3 radius{0,std::sin(j*pi/6),std::cos(j*pi/6)};
        const V3 start=dial+V3{.41f,0,0};
        tube(start+radius*5.9f,start+radius*6.69f,j%3?.135f:.25f,legs,4);
    }
    tube(dial+V3{.27f,0,0},dial+V3{.89f,0,0},.74f,brass,8);
}

void Builder::furnishing(Room id,int station) {
    const bool equipment=map.workshop==Workshop::Equipment;
    const bool projects=map.workshop==Workshop::Hours;
    bool storage=id==Room::Warehouse || id==Room::Archives || (id==Room::Dispatch && !station);
    if(storage && (!projects || id==Room::Archives)) {
        for(int j:{-1,1}) for(int k:{-1,1}) box(j*21.f,k*8.f,0,1.45f,1.45f,43,legs);
        for(int s=0;s<3;++s) {
            box(0,0,s*14.f,44,18,1.27f,id==Room::Archives?oak:Palette{0xcc7136,Steel});
            if(id==Room::Archives) {
                for(int k=0;k<12;++k) {
                    const float u=k*3.35f-18.6f;
                    box(u,0,s*14.f+1.27f,3.13f,14,11,{choose({0x583c31,0x955637,0x374b51,0x747559,0xccb58c}),Paper});
                    box(u,7.05f,s*14.f+6.32f,2.38f,.16f,4.33f,sheet);
                }
            } else {
                stack(-10,0,s*14.f+1.27f,(s+2)*2,.78f);
                stack(10,0,s*14.f+1.27f,4,.83f);
            }
        }
        return;
    }
    if(id==Room::Production && equipment) {
        box(0,0,0,48,32,11,legs);
        box(0,-6,11,46,19,29,{0x31706e,Steel});
        box(0,4,14,39,1.4f,19,{0x183544,Glass});
        box(-8,8,11,15,10,2.84f,white);
        box(16,9,11,12,10,18,white);
        for(int i=0;i<3;++i) box(13+i*3.f,14.15f,23,2,.61f,2,i?felt:Palette{0xe18852,Bulb});
        tube({0,0,38},{0,0,47},1.1f,legs,6);
        oval(0,0,47,2,2,2,{0x51c787,Bulb});
        return;
    }
    if(id==Room::Production && !projects) {
        stack(-8,0,0,12,1.16f);
        stack(12,1,0,8,.89f);
        return;
    }
    if((id==Room::Board && !station) || (id==Room::Sales && !station)) {
        const int count=id==Room::Board?4:2;
        float length=count*23.f;
        box(0,0,0,length+21,71,.29f,{0x906453,Fabric});
        box(0,0,.29f,length*.73f,11,15,walnut);
        box(0,0,15.29f,length,30,1.86f,oak);
        for(int i=0;i<count;++i) for(int side:{-1,1}) {
            float u=(i+.5f-count*.5f)*23;
            chair(u,side*21.5f,.3f,side>0?0:pi);
            box(u,side*8.7f,17.16f,6,9,.41f,sheet);
            tube({u+6,side*6.f,17.16f},{u+6,side*6.f,20},1.33f,white,7);
        }
        return;
    }
    if((id==Room::Board && station) || (id==Room::Showroom && station) ||
       (id==Room::Warehouse && projects && station)) {
        for(float u:{-25.f,25.f}) box(u,0,0,1.8f,7,47,legs);
        box(0,0,11,58,1.8f,35,white);
        box(0,1,13,55,.73f,31,{0x243645,Screen});
        for(int j=0;j<5;++j) {
            box(-18+j*8.f,1.5f,16,5.9f,.5f,9+j*3.f,{0x74b29b,Screen});
            box(20,1.5f,18+4.f*j,8,.5f,1.5f,{0xeeb54e,Screen});
        }
        return;
    }
    if(id==Room::Showroom || (id==Room::Quality && !station) || (id==Room::Billing && station)) {
        box(0,0,0,31,21,14,white);box(0,0,14,36,25,2,brass);
        for(int i:{-1,1}) {
            tube({i*8.f,0,16},{i*8.f,0,21},6,legs,12);
            oval(i*8.f,0,25,4,4,5,{0x6da59e,Steel});
        }
        return;
    }
    bool director=(id==Room::Director && station==0);
    if(director) {
        box(0,3,.05f,81,64,.38f,felt);
        for(float k:{-1.f,1.f}) {
            box(k*38,3,.44f,.47f,59,.08f,brass);
            box(0,3+k*29.5f,.44f,76,.49f,.08f,brass);
        }
    }
    for(int i:{-1,1}) {
        if(i<0) {
            box(-19,0,0,11,18,15,walnut);
            for(int k=0;k<3;++k) box(-19,9.2f,3+4.f*k,6,.6f,.77f,brass);
        } else box(22,0,0,1.6f,18,15,legs);
    }
    box(0,0,15,52,23,1.7f,director?walnut:oak);
    if(director) {
        box(0,3,16.71f,31,12,.19f,felt);
        if(map.where!=Place::Building) readingLamp({22,-5.5f,16.72f},-.54f,.17f);
    }
    monitor(2,-4,17,director?1.16f:.94f);
    chair(0,19,.42f,.15f);
    box(-17,1,16.72f,9,13,.92f,sheet);
    box(-17,4,17.66f,8,1,.32f,brass);
    tube({19,5,16.75f},{19,5,21},2.18f,sheet,10);
    tube({19,5,21},{19,5,21.1f},1.77f,walnut,10);
    if(id==Room::Capital || id==Room::Management || projects) {
        for(int k=0;k<5;++k) box(-19.f+k*1.4f,-7,17,1.14f,5,7+float(k%3),k%2?felt:leather);
    }
}

void Builder::room(Room id,int n) {
    const bool hall=map.where==Place::Building;
    const bool works=id==Room::Warehouse || id==Room::Production || id==Room::Quality;
    const bool factory=works && map.workshop!=Workshop::Hours;
    const uint colours[]={0x5b7168,0x486266,0x7b513c,0xa56b4a};
    const Palette wall{colours[int(id)/3],Concrete};
    const Palette floor=factory?Palette{0x9a9c95,Concrete}:Palette{0xc48f5b,Wood};
    box(0,0,-7,195,195,7,casing);
    box(0,0,0,191,191,.63f,floor);
    // Window area lights are inside the pane, directly behind the blinds.
    fixture({-44,-90.85f,38},118,{.53f,.73f,.87f,3});
    fixture({57,-90.85f,37},108,{.63f,.78f,.91f,3});
    if(!hall && !factory) fixture({-90.65f,-48,39},117,{.57f,.72f,.85f,4});
    for(int side=0;side<2;++side) {
        Group half(pose,{},side?-pi*.5f:0);
        box(0,-96,0,196,4,6,walnut);
        box(0,-96,6,196,4,61,side?wall:casing);
        box(0,-96,67,198,4.6f,2.8f,walnut);
        box(0,-93,0,194,2,4,walnut);
        box(0,96,0,195,3.4f,2.4f,walnut);
        for(int i=-2;i<=2;++i) {
            if(side && i<1) continue;
            box(i*34.f,-93.3f,14,33.3f,2,43,legs);
            box(i*34.f,-92.1f,15.5f,30.86f,1,39.5f,{0x648d9c,Glass});
            box(i*34.f,-91.4f,15,1.4f,.61f,42,legs);
            box(i*34.f,-90.98f,45,32,.7f,1.3f,legs);
            box(i*34.f,-91,13.3f,34,5,1.4f,casing);
            if(detail && !factory) {
                // Real slats and rails. Different openings break up the
                // reflected sky and let the window light through the gaps.
                const float u=i*34.f;
                const int count=3+((i+2)*3+side)%5;
                box(u,-90.5f,56,33,3,1.22f,brass);
                for(int j=0;j<count;++j) {
                    const float z=54.36f-j*2.5f;
                    box(u,-90.44f,z,32,2.07f,.55f,{0xdbc79d,Fabric});
                    box(u,-89.52f,z-.34f,32,.27f,.48f,oak);
                }
                for(float sign:{-1.f,1.f}) {
                    box(u+sign*11,-89.24f,56-count*2.5f,.16f,.22f,count*2.5f,brass);
                    box(u+sign*16.6f,-91.92f,8,1.33f,3.9f,51,walnut);
                }
            }
        }
    }
    // The chart hangs on its own wall panel, away from the window reveal.
    for(int i=0;i<3;++i) {
        float x=-91.5f,y=4+i*27.f;
        box(x-1.6f,y,6,.71f,.58f,60,{0x344c41,Steel});
    }
    box(-93,30,23,2,45,32,brass);
    box(-91.7f,30,25,1,42,28,sheet);
    for(int j=0;j<4;++j)
        box(-91,20+j*7.f,29,.8f,4,8+j*3.f,j==3?leather:felt);
    if(factory) {
        for(int i=0;i<6;++i) {
            box(-66+i*21.f,71,.67f,13,1.67f,.12f,0xeab443);
            box(72,-66+i*21.f,.67f,1.67f,13,.12f,0xeab443);
        }
    } else {
        box(0,-82,0,99,14,18,walnut);box(0,-82,18,101,15,1.6f,oak);
        for(int j=-2;j<=2;++j) {
            box(j*18.f,-74.85f,1.2f,17,.75f,15.4f,oak);
            box(j*18.f,-74,12.9f,5,.69f,.81f,brass);
        }
        for(int i=0;i<8;++i) box(11+i*2.6f,-81,19.7f,2.23f,9,8+float(i%3),i%2?leather:felt);
        tube({-32,-82,19.73f},{-32,-82,32},.8f,brass);
        tube({-32,-82,31},{-32,-82,38},7,lampShade,12,.67f);
        fixture({-32,-78.8f,30.12f},57,{1.38f,.694f,.254f,1});
        for(int i=0;i<2;++i) {
            const float u=i?-78.f:74.f,v=i?65.f:-76.f;
            houseplant(u,v,.66f,1);
        }
        if(!hall && id!=Room::Board) {
            box(10,73,2,72,19,7,leather);box(10,81,9,72,5,13,leather);
            for(int j=-1;j<=1;++j) box(10+j*22.f,70,9,21.4f,15,3.7f,{0xb28068,Fabric});
            for(int i:{-1,1}) box(10+i*35.f,73,4,5,20,12,walnut);
            if(id==Room::Director) lounge();
        }
    }
    for(int k=0;k<2;++k) {
        const auto& a=iso::stations[int(id)][k];
        Group origin(pose,{a.x*1.28f,a.y*1.28f,.69f},0,1);
        tag=(hall?n:k)+1;
        furnishing(id,k);
    }
    tag=0;
}

void Builder::interior() {
    // A cutaway sits on a dark plinth. Its two walls leave both workstations
    // within the projected room footprint.
    bool hall=map.where==Place::Building;
    box(0,0,-28,4200,4200,0,{0x514133,Wood});
    float side=hall?447.f:220.f;
    // A double brass rule around the desk blotter catches the window light.
    const float border=side+76;
    box(0,0,-27.99f,border,border,.84f,{0x203a35,Fabric});
    for(int i=0;i<4;++i) {
        Group turn(pose,{},i*pi/2);
        box(0,border*.5f-6,-27.14f,border-11,.57f,.06f,brass);
        box(0,border*.5f-8.2f,-27.14f,border-16,.24f,.06f,brass);
        for(int k=-1;k<=1;k+=2)
            tube({k*(border*.5f-13),border*.5f-13,-27.13f},
                 {k*(border*.5f-13),border*.5f-13,-26.9f},1.61f,brass,10);
    }
    box(0,0,-27.15f,side-6,side-6,3.15f,{0x261d17,Wood});
    box(0,0,-24,side,side,1.21f,brass);
    box(0,0,-22.8f,side,side,11.8f,walnut);
    box(0,0,-11,side-1,side-1,3,brass);
    box(0,0,-8,side-4,side-4,7.8f,{0xb6aa93,Stone});
    if(!hall) {room(map.room,0);return;}
    for(int j=0;j<3;++j) {
        Group offset(pose,{j==2?106.f:-106.f,j==1?106.f:-106.f,7});
        room(Room(3*int(map.building)+j),j);
    }
    box(106,106,0,194,194,6,{0xb3aea1,Tile});
    box(88,97,6,128,86,1,{0x487262,Fabric});
    box(89,93,7,71,41,9,oak);
    for(int i=0;i<5;++i) box(82+i*.2f,88,16+i*.5f,15,21,.5f,i==4?leather:sheet);
    for(int k=0;k<3;++k) {
        for(int i=0;i<2;++i) chair(57.f+k*30,60+i*61.f,7,i?0:pi);
        houseplant(177,55+k*49.f,6,1.08f);
    }
}

void Builder::desktop() {
    // A close-up of the director's desk. Interaction anchors in office.cpp
    // are projected into this local coordinate system.
    box(0,0,-9,3900,3900,0,{0x402e23,Wood});
    box(0,0,-9,818,578,2,walnut);
    box(0,0,-7,820,580,6,map.sites>1?walnut:oak);
    box(51,35,-1,280,192,.86f,felt);
    for(float u:{-1.f,1.f}) box(51+u*137,35,-.14f,1.12f,186,.14f,brass);
    for(float v:{-1.f,1.f}) box(51,35+v*93,-.14f,274,1,.14f,brass);
    monitor(52,-31,0,4.52f);
    for(int i=0;i<4;++i) {
        box(-72,-34,.7f+i*5,72,53,1.25f,legs);
        box(-72,-34,2+i*5.f,61,44,2.6f,sheet);
    }
    box(-72,-34,19.8f,49,23,.7f,{0xc09962,Paper});
    for(int k=0;k<3;++k) {
        Group file(pose,{-14.f+k*2,74.f-k*3,float(k*3)},.08f*(k-1));
        box(0,0,0,71,61,1.75f,k==2?leather:oak);
        box(0,0,1.75f,67,58,1.18f,sheet);
        for(int j=0;j<6;++j) box(3,j*4.f-11,2.96f,43,1,.1f,0x778685);
        box(-18,-21,2.97f,17,4,.16f,0xa85d36);
    }
    // Folded airmail and a wax seal on top of the document tray.
    const Palette ink{0x344052,Fabric},seal{0x902e26,Trim};
    tube({-94,-45,20.54f},{-72,-31,20.54f},.32f,walnut,5);
    tube({-72,-31,20.54f},{-50,-45,20.54f},.32f,walnut,5);
    tube({-72,-31,20.55f},{-72,-31,21.43f},3.4f,seal,13);
    tube({-72,-31,21.44f},{-72,-31,21.59f},2,brass,10);
    // A stitched cover, ruled pages, corner folds and a bookmark.
    {
        Group ledger(pose,{122,47,0},.064f);
        box(0,0,0,79,66,2,walnut);
        box(0,0,2,75,64,6.7f,sheet);
        for(int n=1;n<=5;++n) box(0,0,n+.9f,75.3f,64.3f,.13f,{0x948871,Paper});
        for(int k:{-1,1}) {
            const float u=k*19.f;
            box(u,0,8.72f,37,64,.26f,sheet);
            for(int j=0;j<10;++j) box(u,-22+j*5.f,9,32,.24f,.1f,0x8b9f91);
            for(float j:{-1.f,1.f}) box(u+9*j,0,9,.27f,47,.08f,0xb6826c);
            box(u,-26,9,30,3,.08f,0x436d5a);
            for(int j=0;j<8;++j) {
                box(u-13,-19.4f+j*5,9.1f,4,.69f,.1f,ink);
                box(u+2,-19.4f+j*5,9.1f,11-2.f*(j%3),.83f,.1f,ink);
                box(u+13,-19.4f+j*5,9.1f,4,.61f,.1f,j%3==2?seal:ink);
            }
        }
        box(0,4,9,3.6f,72,.41f,{0xa4412e,Fabric});
    }
    // Glazed porcelain, a saucer, dark coffee and an annulus of crema.
    {
        Group cup(pose,{138,-52,0});
        const Palette ceramic{0xf0e8d6,Enamel};
        tube({0,0,0},{0,0,1.66f},16,ceramic,32,1.12f);
        tube({0,0,1.65f},{0,0,2.1f},16,brass,32);
        tube({0,0,2.1f},{0,0,2.39f},15.45f,ceramic,32);
        tube({0,0,2.38f},{0,0,24},9,ceramic,32,1.31f);
        tube({0,0,24},{0,0,24.15f},10.66f,{0x925422,Trim},32);
        tube({0,0,24.15f},{0,0,24.3f},9.7f,{0x371d0e,Enamel},32);
        for(int n=0;n<19;++n) {
            auto handle=[](float a){float x=7.6f+8.6f*std::cos(a);
                return V3{x,-x*.48f,13.3f+7.3f*std::sin(a)};};
            tube(handle(-1.45f+n*.15f),handle(-1.295f+n*.15f),1.5f,ceramic,7);
        }
        for(int k=0;k<20;++k) {
            float a=k*2.4f;
            oval(std::cos(a)*9.7f,std::sin(a)*9.7f,24.36f,.46f,.53f,.1f,{0xc99459,Trim},3,6);
        }
    }
    tube({45,66,1.5f},{75,82,1.5f},1.54f,ink,10);
    tube({75,82,1.5f},{80.6f,85,1.5f},1.53f,brass,10,.22f);
    tube({44,65.48f,1.55f},{55,71.33f,1.55f},1.81f,brass,12);
    tube({47,66.78f,3.33f},{56,71.57f,3.33f},.42f,brass,5);
    readingLamp({129,-112,-1},0,1);
    // A receipt and a round-handled seal under the lamp, clear of the HUD.
    if(detail) {
        Group pad(pose,{160,-11,0},-.18f);
        box(0,0,0,34,47,1.28f,leather);
        box(0,.4f,1.3f,30,43,.51f,sheet);
        box(-5,-17,1.83f,15,2,.19f,felt);
        for(int i=0;i<7;++i) {
            box(-5,-12+i*3.28f,1.83f,12.f-i%3*2,.61f,.12f,ink);
            box(8,-12+i*3.28f,1.83f,7,.61f,.12f,ink);
        }
        tube({-6,14,1.83f},{-6,14,1.94f},4,seal,20);
        tube({7,13,1.83f},{7,13,4.22f},5.5f,brass,24);
        tube({7,13,4.22f},{7,13,5},4.75f,walnut,24,.76f);
        tube({7,13,5},{7,13,11},2.4f,walnut,16,.82f);
        oval(7,13,12,3.42f,3.42f,3.6f,{0x812d1d,Enamel},8,18);
    }
    houseplant(-90,-73,-1,1.43f);
}
}} // namespace gui::gfx
