#include "model.hpp"

namespace gui { namespace gfx {
namespace {
const Palette stone{0xdaceb7,Stone},iron{0x394547,Steel},brass{0xc6914c,Steel},
    walk{0xbdb8ac,Tile},quay{0x8b8a7e,Concrete},asphalt{0x45454a,Asphalt},
    white{0xeee8d7,Paint},glass{0x427875,Glass},ivory{0xeee8da,Steel},wood{0x9e6436,Wood};
const uint tones[]={0x287567,0xa84832,0x28556f,0xcb8f39};
}
void Builder::crossings(float x,float y,float z,bool signals) {
    Group intersection(pose,{x,y,z});
    if(map.where==Place::City && map.cityStyle==MapView::LakeTown) {
        box(0,0,0,55,55,0,{0xad9e85,Stone});
        return;
    }
    box(0,0,0,55,55,0,asphalt);
    for(int j=0;j<4;++j) {
        Group side(pose,{},j*pi/2);
        for(int i=-6;i<=6;++i) box(33,i*3.8f,.025f,9,2.2f,0,white);
        box(42,-12.5f,.03f,1,22,0,white);
        if(!signals || !detail) continue;
        tube({30,-31,1},{30,-31,19},.67f,iron,6,.57f);
        box(30,-31,19,1,19,.72f,iron);
        box(30,-21,13,1.5f,2.2f,6.6f,iron);
        for(int k=0;k<3;++k) {
            const bool on=(j%2==0?k==0:k==2);
            box(30.81f,-21,13.4f+k*2.15f,.32f,1.56f,1.51f,
                on?Palette{k?0xe74122u:0x2ac690u,Bulb}:iron);
        }
    }
}

// A street kiosk, striped canvas awning and outdoor seating. Local origin is
// the bar. Tall buildings never occupy this part of the public promenade.
void Builder::terrace(float x,float y,float z,int theme) {
    Group cafe(pose,{x,y,z});
    const Palette canvas{tones[theme%4],Fabric};
    box(0,0,0,41,21,15,{0x6b4730,Wood});
    box(0,0,8,41.6f,21.6f,6,glass);
    box(0,11,6,43,4,1.5f,wood);
    box(0,0,15,44,24,1.42f,iron);
    for(int j=-5;j<=5;++j) {
        box(j*3.98f,14,14,4,9,1,j%2?canvas:white);
        box(j*3.98f,18,12.5f,4,1,1.68f,j%2?canvas:white);
    }
    for(int j:{-1,1}) {
        float u=j*36.f;
        tube({u,6,0},{u,6,14},.46f,iron,5);
        tube({u,6,4},{u,6,4.75f},4.9f,stone,12);
        tube({u,6,12},{u,6,15.2f},10,canvas,9,.06f);
        for(float side:{-1.f,1.f}) {
            box(u+side*6.3f,6,0,3.3f,3.4f,2.5f,wood);
            box(u+side*8,6,2,1,3.4f,3,wood);
        }
    }
    if(activity) for(int k=-1;k<=1;++k) person(k*8.f,16,0,vary(.85f,1.05f));
}

void Builder::park(float x,float y,float z,int theme) {
    Group square(pose,{x,y,z});
    box(0,0,0,102,103,.62f,stone);
    box(0,0,.62f,96,97,.23f,{0x688148,Grass});
    for(int j=0;j<4;++j) {
        Group part(pose,{},j*pi/2);
        box(0,31,.85f,12,40,.03f,walk);
        tree(28,31,.85f,vary(29,52));
        if(detail) {
            bench(18,14,.85f);
            tree(23,38,.85f,14,true);
            tree(35,21,.85f,16,true);
        }
    }
    tube({0,0,.85f},{0,0,1.14f},21,walk,18);
    tube({0,0,1.14f},{0,0,3},14,stone,18);
    if(theme%2) {
        tube({0,0,3},{0,0,3.3f},13,{0x287776,Water},18);
        tube({0,0,3},{0,0,9},1.4f,stone,8);
        tube({0,0,8},{0,0,11},1.8f,brass,12,3);
    } else tree(0,0,3,51);
}

void Builder::campusEdge(int j) {
    Group side(pose,{},j*pi/2);
    box(0,229,1.5f,470,16,.32f,walk);
    box(0,236,1.82f,474,2,.38f,stone);
    box(0,352,-2,475,119,3.5f,walk);
    box(0,505,-2,694,196,3.5f,walk);
    for(int k=-6;k<=6;++k) {
        box(k*3.5f,265,.15f,1.88f,51,.016f,white);
        if(k && std::abs(k)%2==1) {
            box(k*34.f,219,1.82f,12,8,.72f,stone);
            tree(k*34.f,219,2.54f,vary(27,46));
            if(detail && std::abs(k)<4) bench(k*34.f+15,223,1.82f);
        }
        if(k%2==0 && k) {
            lamp(k*31.f,233,1.84f,25);
            if(detail>=2) {
                // Cast drain grates and a bevel at the road's low point.
                const float u=k*31.f;
                box(u,239,.13f,10,3.62f,.16f,{0x272f32,Steel});
                for(int n=-4;n<=4;++n)
                    box(u+n,239,.29f,.47f,3.36f,.14f,{0x556065,Steel});
                box(u,237,.15f,11,.45f,1.47f,stone);
            }
            if(detail) {
                box(k*32.f,309,1.5f,19,14,.72f,stone);
                tree(k*32.f,309,2.23f,vary(26,40));
            }
        }
    }
    // The service road and the bays continue through a single dropped kerb.
    box(0,370,1.54f,222,65,0,asphalt);
    box(0,316,1.55f,24,47,0,asphalt);
    for(float sign:{-1.f,1.f}) {
        box(11.6f*sign,370,1.59f,.62f,64,0,white);
        for(int k=1;k<=6;++k) {
            float u=(11.55f+k*15.8f)*sign;
            box(u,352,1.59f,.72f,28,0,white);
            box(u,389,1.59f,.72f,28,0,white);
            if(random()<.56f) car(u-sign*8,352,1.65f,-pi/2,false);
            if(random()<.37f) car(u-sign*8,389,1.65f,pi/2,false);
        }
        for(float y:{333.f,405.f}) box(sign*63,y,1.6f,99,6,1.6f,stone);
        for(int k=0;k<6;++k) tree(sign*(21+16*k),334,3.2f,vary(6,11),true);
    }
    for(float sign:{-1.f,1.f}) {
        const float u=sign*176;
        if(sign*(j%2?1:-1)>0) {
            box(u,359,1.56f,101,75,.58f,{0xaa9773,Wood});
            terrace(u,354,2.15f,j);
            for(int k=-1;k<=1;++k) {
                box(u+k*33,386,2.15f,22,6,2,stone);
                tree(u+k*33,386,4.15f,11,true);
            }
            if(detail) lamp(u-45,385,2.15f,22);
        } else {
            park(u,353,1.56f,j);
        }
    }
    const int floors=j==1||j==2?4:2;
    for(int k=-2;k<=2;++k) {
        const int high=floors+int(random()*4);
        const float w=vary(88,112),d=vary(78,97);
        tower(k*125.f,468,1.54f,w,d,high,int(random()*6),false);
        if(detail) {
            tree(k*125.f+55,411,1.56f,vary(31,48));
            if(activity) person(k*125.f+32,413,1.56f);
        }
        if(detail && k%2==0) {
            box(k*125.f-11,492,3.32f+high*16,w*.45f,25,1,{0x517448,Grass});
            tree(k*125.f-13,492,4.32f+high*16,13,true);
        }
    }
    if(detail) for(int k=-2;k<=2;++k)
        tower(k*129.f,605,0,100,104,3+int(random()*8),int(random()*6),false);
    tower(-365,351,0,101,88,3+(j%2),j+1,false);
    for(int k=0;k<5;++k) tree(-307,306+k*30.f,0,vary(29,42));
}

void Builder::cityBlock(int i,int j) {
    const float x=11+i*306.f,y=11+j*306.f;
    Group block(pose,{x,y,0});
    const bool edge=std::abs(i)>1 || j<-1;
    if(edge && detail) --detail;
    box(0,0,-4,252,252,5.52f,walk);
    if(!edge) for(int n=0;n<4;++n) {
        Group corner(pose,{},n*pi/2);
        box(0,125,1.53f,249,1.5f,.35f,stone);
        lamp(-78,120,1.52f,23);
        if(detail) {
            bench(8,116,1.54f);
            tree(77,116,1.54f,vary(23,34));
            if(activity) person(-44,113,1.54f,.94f);
        }
    }
    for(auto p:iso::cityCenters) if(p.x==x && p.y==y) return;
    if(j==1 && map.cityStyle==MapView::LakeTown) {
        lakeside(i);
        return;
    }
    if(j==1) {
        box(0,95,1.54f,252,47,.25f,wood);
        box(0,121,1.81f,250,1.7f,3.6f,iron);
        for(int k=-3;k<=3;++k) {
            box(k*34.f,122,1.55f,3.7f,3.2f,5.1f,brass);
            if(k%2 && i) tree(k*34.f,76,1.55f,vary(18,32));
        }
        if(i==0) {
            // Customs yard, including a clear truck lane facing the pier.
            box(0,0,1.9f,57,252,0,asphalt);
            for(int k:{-1,1}) {
                box(k*28.f,0,1.97f,1,244,0,white);
                tower(k*74.f,-42,1.53f,75,86,2,1,false);
                for(int h=0;h<3;++h) {
                    const float px=k*(46+22.f*h);
                    box(px,17,1.56f,1.2f,30,0,white);
                    if(h) car(px-11*k,22,1.57f,pi/2,true);
                }
            }
            car(16,56,1.95f,pi/2,true);
        } else if(i<0 && !edge) {
            tower(-62,-44,1.54f,91,104,3,1,false);
            park(51,-47,1.54f,1);
            terrace(52,49,1.56f,3);
            for(int n=0;n<4;++n) car(-88.f+n*18,43,1.55f,-pi/2,false);
        } else {
            tower(57,-43,1.55f,94,120,3,(map.region+3)%6,false);
            tower(-56,-45,1.55f,92,101,2,(map.region+5)%6,false);
            if(detail) terrace(-45,44,1.55f,map.region);
        }
        return;
    }
    if(i==-1 && j==-1) {
        park(-52,52,1.54f,0);park(53,-53,1.54f,1);
        tower(-61,-59,1.53f,82,87,4,map.region%6,false);
        terrace(54,40,1.55f,map.region+2);
        box(51,85,1.55f,101,15,1,stone);
        for(int n=0;n<6;++n) tree(10+n*17.f,85,2.58f,17,true);
        return;
    }
    for(int a=0;a<2;++a) for(int b=0;b<2;++b) {
        float u=a*111.f-55,v=b*111.f-55;
        if(random()<.14f) {
            park(u,v,1.53f,a+b);
            continue;
        }
        const int levels=int(vary(2,j<0?10.f:5.f));
        const int style=int(random()*6);
        tower(u,v,1.53f,vary(72,98),vary(68,96),levels,style,false);
    }
}

void Builder::citySite(int k) {
    tag=k+1;
    auto center=iso::cityCenters[k];
    Group site(pose,{center.x,center.y,1.6f});
    if(k==1) {
        if(map.cityStyle==MapView::LakeTown) {
            lakePier();
            return;
        }
        box(0,27,-5.6f,406,228,6,quay);
        if(map.era<MapView::Industrial) {
            // A break-bulk quay. Keep the same operating footprint as the
            // container port so navigation and camera targets stay aligned.
            for(int i=-4;i<=4;++i) for(int j=-1;j<=1;++j) {
                const float x=i*38.f,y=j*33.f;
                const int count=1+int(random()*3);
                for(int n=0;n<count;++n) {
                    box(x,y,.5f+n*15,31,26,14.8f,wood);
                    if(detail) for(float side:{-1.f,1.f}) box(x+side*11,y,.6f+n*15,1.5f,27,15,iron);
                }
            }
            box(0,184,-5,292,58,19,{0x193635,Steel});
            box(0,184,14,293,58,1.6f,wood);
            for(int n=0;n<7;++n) box(-150-n*7.f,184,-5,7,56-n*8.f,20,iron);
            box(18,184,15.6f,82,51,24,ivory);
            box(18,184,37,84,52,7,glass);
            box(18,184,44,88,54,2,ivory);
            for(float s:{-1.f,1.f}) {
                const float x=96*s;
                tube({x,184,15},{x,184,101},1.8f,wood,8,1);
                tube({x,184,93},{x+47*s,184,16},.7f,iron,5);
                tube({x,184,95},{x-46*s,184,25},.7f,iron,5);
                tube({x,184,24},{x-42*s,184,61},1.4f,wood,6);
                tube({18+17*s,184,46},{18+17*s,184,78},8.5f,{0xbd5d39,Steel},12);
                tube({18+17*s,184,78},{18+17*s,184,85},9,iron,12);
            }
            return;
        }
        for(int i=0;i<6;++i) for(int j=0;j<4;++j) {
            float u=-100+i*39.f,v=-51+j*19.f;
            const int decks=1+int(random()*3);
            for(int n=0;n<decks;++n) {
                box(u,v,.48f+n*14,37,17.3f,13.8f,
                    {choose({0xa1482b,0x265270,0x49847f,0xd4b267,0x974a32}),Steel});
                for(float side:{-1.f,1.f}) box(u+side*17.7f,v,n*14+.55f,.87f,17.6f,13.8f,iron);
            }
            if(detail) for(int rib=-3;rib<=3;++rib)
                box(u+rib*4.7f,v,decks*14+.3f,1,17,.57f,iron);
        }
        for(float x:{-149.f,109.f}) {
            for(int j:{-1,1}) {
                box(x+j*17,68,.4f,5,28,7,iron);
                box(x+j*17,68,7,5,7,66,0xd89a37);
                box(x+j*17,99,70,5,148,6,0xe2ad45);
                tube({x+j*17,60,105},{x+j*17,161,76},.83f,iron,5);
                tube({x+j*17,60,105},{x+j*17,27,76},.83f,iron,5);
                box(x+j*17,60,76,4,4,30,0xe1ac39);
                box(x+j*13,127,45,1,1,28,iron);
            }
            box(x,43,76,40,19,9,white);
            box(x,125,71,34,9,5,iron);
            box(x,127,31,36,15,14,{0x9d4432,Steel});
            if(detail) car(x-27,55,.49f,pi/2,true);
        }
        // Container vessel. The angled bow, railings and stacked bridge keep
        // the silhouette readable when the camera is pulled back.
        box(0,184,-5,313,53,20,{0x204054,Steel});
        for(int j=0;j<6;++j) box(-161-j*8.f,184,-5,8,51-j*8.f,20,{0x204054,Steel});
        box(100,184,15,58,46,22,ivory);
        box(108,184,37,36,52,7,glass);box(108,184,44,39,54,3,ivory);
        box(141,184,15,11,17,43,iron);
        box(141,184,46,11.5f,17.5f,7,0x9b3520);
        for(int i=0;i<6;++i) for(int j:{-1,1})
            box(i*36-133.f,184+j*10.f,15,35,19,14.f*(i%2+1),
                {choose({0xa54c34,0xe4b551,0x31756b,0x415f7a}),Steel});
        return;
    }
    box(0,0,-.08f,224,213,.12f,{0xb3ae99,Stone});
    if(Site(k)==Site::Exchange && map.cityStyle==MapView::Arcades) {
        arcades();
    } else if(Site(k)==Site::Innovation && map.cityStyle==MapView::MillYard) {
        millYard();
    } else if(map.cityStyle==MapView::LakeTown) {
        courtyard(Site(k));
    } else if(k==0) {
        // The same four landmarks in the same order as the walkable campus.
        Group miniature(pose,{0,0,.05f},0,.474f);
        for(int j=0;j<4;++j) {
            const auto& lot=iso::campusLots[j];
            const float u=lot.u+lot.w*.5f,v=lot.v+lot.h*.5f;
            if(j==2) factory(u,v,0);
            else tower(u,v,0,lot.w-3,lot.h-3,
                       j==0?8+std::min(2,(map.sites-1)/2):4,j==3?4:j,true);
        }
    } else if(k==4) {
        tower(0,-31,.05f,171,87,5,4,true);
        for(int i=-4;i<=4;++i) {
            tube({i*17.f,38,1},{i*17.f,38,61},4.8f,stone,10,.9f);
            box(i*17.f,38,58,12,12,4,stone);
        }
        box(0,33,61,166,37,7,stone);
        tube({0,-31,83},{0,-31,97},35,stone,20);
        oval(0,-31,96,36,36,27,{0x28605a,Trim},7,20);
        tube({0,-31,122},{0,-31,133},4,brass,8,.1f);
        for(int j=0;j<6;++j) box(0,49+j*4.f,.05f,165+j*4.f,5,6-j*.92f,stone);
    } else if(k==5) {
        tower(-54,-24,.05f,89,124,6,3,true);tower(65,15,.05f,72,144,4,0,true);
        box(0,3,37,72,27,13,glass);
        box(0,3,50,73,28,1.5f,ivory);
        for(int i=-1;i<=2;++i) box(i*9.f,17,37,1.5f,1,13,ivory);
        terrace(-49,72,.05f,0);
    } else {
        tower(-46,-28,.05f,95,131,k==2?12:5,k==2?3:1,true);
        tower(58,12,.05f,86,107,k==2?9:4,k==2?0:5,true);
        if(k==2) {
            box(-51,-33,194,66,78,16,glass);
            box(-51,-33,210,67,79,3,ivory);
            tube({-51,-33,213},{-51,-33,255},1.85f,iron,6,.16f);
            for(int n=0;n<4;++n) box(102,4+n*14.f,0,2,3,147,brass);
        } else terrace(-47,64,.05f,1);
    }
    tag=0;
    for(int i=0;i<6;++i) tree(-93+i*36.f,100,.08f,vary(23,40));
}

void Builder::city() {
    const uint waters[]={0x2e6570,0x266865,0x286976,0x305264,0x405968,0x38747a,0x396375,0x236975};
    box(0,0,-4,5800,5800,0,{waters[map.region%8],Water});
    box(11,-295,-3.9f,2142,1476,3.7f,asphalt);
    for(int j=-3;j<=0;++j) road(11,164+j*306.f,-.02f,2142,0);
    for(int i=-3;i<=2;++i) {
        const float x=164+i*306.f;
        road(x,-295,.08f,1476,pi/2);
        for(int j=-3;j<=0;++j)
            crossings(x,164+j*306.f,.18f,std::abs(i)<=1 && j>=-1);
        if(i!=-2 && i!=1) {
            box(x,428,.18f,54,30,1.4f,walk);
            box(x,439,1.61f,53,2,4,iron);
        }
    }
    box(11,1326,-4,3048,1030,4,asphalt);
    for(int i=-5;i<=4;++i) {
        Group bank(pose,{11+i*245.f,918,0});
        box(0,0,0,232,194,1.52f,walk);
        tower(-50,16,1.54f,88,107,3+i*i%5,(i+6)%6,false);
        tower(54,3,1.54f,91,92,4,(i+7)%6,false);
        tree(-67,-68,1.57f,35);
        tree(32,-68,1.57f,47);
    }
    for(float u:{-448.f,470.f}) {
        Group span(pose,{u,627,0});
        if(map.cityStyle==MapView::LakeTown) {
            stoneBridge();
            continue;
        }
        box(0,0,-.08f,56,372,.38f,asphalt);
        for(float x:{-1.f,1.f}) {
            box(x*27,0,.36f,2.7f,374,3.66f,ivory);
            box(x*1,0,.37f,.68f,373,0,0xefcb6b);
            for(int k=-7;k<=7;++k) box(x*13,k*25.f,.37f,.75f,13,0,white);
            for(float y:{-94.f,94.f}) {
                box(x*25,y,-4,5,12,118,ivory);
                for(int s:{-1,1}) for(float a:{25.f,45.f,67.f,89.f})
                    tube({x*25,y,100+a*.12f},{x*25,y+s*a,4},.83f,ivory,4);
                box(0,y,79,49,7,5,ivory);
            }
        }
        if(activity && u<0) {
            car(7,112,.51f,pi/2,true);
            car(-18,-53,.51f,-pi/2,false);
        }
    }
}
}} // namespace gui::gfx
