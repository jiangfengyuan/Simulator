#include "drawing.hpp"

namespace gui {
using namespace drawing;
namespace {
void desktop(Drawing& d,bool hq) {
    Paint wood=hq?0x7d4732:0xd49253,lit=hq?0xc67c4a:0xffc882,shade=hq?0x211c21:0x7b4436;
    d.grad(0,357,1280,363,lit,wood);
    Pattern rng(366);
    // Long uninterrupted grain leaves a readable surface for the desk objects.
    for(int j=0;j<240;++j) {
        float x=rng.range(-256,1240),y=rng.range(357,719),w=rng.range(45,354);
        float dy=rng.range(-2,2);
        d.shape({{x,y},{x+w*.53f,y-1.4f},{x+w,y+dy},{x+w*.38f,y+.36f}},
            fade(j%3?shade:lit,int(rng.range(12,34))));
    }
    for(float y:{383.f,438.f,511.f,614.f}) {
        d.box(0,y,1280,1.7f,fade(shade,85));
        d.box(0,y+2,1280,2,fade(lit,145));
    }
    d.shape({{0,357},{1280,357},{1225,384},{0,388}},fade(shade,76));
    d.shape({{0,357},{412,357},{666,720},{0,720}},fade(shade,95));
    d.shape({{568,357},{592,357},{829,720},{783,720}},fade(shade,44));
    d.shape({{1020,357},{1042,357},{1260,720},{1222,720}},fade(shade,65));
    d.shape({{1208,357},{1280,357},{1280,550}},fade(shade,121));
    // A stitched leather blotter, with the working area in perspective.
    d.quad({351,405},{957,405},{1022,691},{261,691},0x233934,0x172e31);
    d.quad({351,400},{957,400},{1022,686},{261,686},hq?0x284047:0x286460,hq?0x1a2934:0x194648);
    for(int i=0;i<2;++i) {
        float ix=i*5.f;
        Paint c=fade(0xf1ba74,i?69:169);
        d.stroke(357+ix,407+ix,950-ix,407+ix,1,c);
        d.stroke(357+ix,407+ix,274+ix,677-ix,1,c);
        d.stroke(950-ix,407+ix,1009-ix,677-ix,1,c);
        d.stroke(274+ix,677-ix,1009-ix,677-ix,1,c);
    }
}

void lamp(Drawing& d,bool lit) {
    // An articulated brass reading lamp.
    d.oval(426,408,86,18,fade(0x321d23,80));
    d.oval(393,392,58,15,0x2c3432);
    d.oval(393,387,58,13,0x926136);
    d.oval(393,384,53,12,0xe2a756);
    d.oval(393,381,41,9,0x35443f);
    d.box(383,359,20,22,0x855233);
    d.box(386,359,6,22,0xfed27a);
    for(float o:{-5.f,5.f}) {
        d.stroke(393+o,362,351+o,245,7,0x514333);
        d.stroke(351+o,245,423+o,162,7,0x614331);
        d.stroke(391+o,362,349+o,245,2,0xffcd73);
        d.stroke(349+o,245,421+o,162,2,0xffdb90);
    }
    static constexpr Point joints[]={{351,245},{423,162},{393,362}};
    for(auto p:joints) {
        d.oval(p.x,p.y,11,11,0x453e31);
        d.oval(p.x,p.y,8,8,0xc18546);
        d.oval(p.x-1,p.y-1,4,4,0xffcf7b);
    }
    d.stroke(423,162,455,180,11,0x554339);
    d.surface={{475,205},{.94f,-.34f},{.34f,.94f}};
    d.round(-19,-42,38,29,6,0xb77e3c);
    d.box(-12,-40,6,24,0xffde83);
    d.quad({-24,-26},{24,-26},{66,32},{-66,32},0x357269,0x103e40);
    d.shape({{-18,-25},{-8,-25},{-18,26},{-53,26}},fade(0x9fc688,110));
    d.oval(0,30,67,15,0xcb9142);
    d.oval(0,32,64,14,0xffe6a3);
    d.oval(0,33,33,11,0xfff5d8);
    if(lit) {
        d.quad({-62,31},{62,31},{165,265},{-167,264},fade(0xffd377,92),fade(0xffd575,0));
        d.glow(0,36,105,90,fade(0xfff2b3,164),fade(0xffd894,0));
    }
    d.surface={};
}

void plant(Drawing& d,float x,float y,float size,bool hq) {
    d.surface={{x,y},{size,0},{0,size}};
    d.oval(38,6,92,15,fade(0x301824,87));
    Pattern p(2196);
    for(int i=0;i<16;++i) {
        float a=p.range(-2.86f,-.22f),w=p.range(13,25),h=p.range(78,169);
        float u=std::cos(a),v=std::sin(a);
        Point tip{u*h,-89+v*h};
        Point mid{u*h*.59f,-86+v*h*.7f};
        d.stroke(0,-52,mid.x,mid.y,2.7f,0x284f3f);
        float x0=mid.x-u*h*.37f,y0=mid.y-v*h*.31f;
        Point b{mid.x+v*w,mid.y-u*w},c{mid.x-v*w,mid.y+u*w};
        d.shape({{x0,y0},b,tip},i%3?0x175441:0x597a3c);
        d.shape({{x0,y0},c,tip},i%4?0x328261:0x8baa51);
        d.stroke(x0,y0,tip.x,tip.y,1.2f,fade(0xffde87,97));
    }
    d.quad({-52,-72},{52,-72},{38,0},{-38,0},hq?0xc38944:0xffe0a4,hq?0x633e2b:0xb7683d);
    d.oval(0,0,38,7,hq?0x633e2b:0xb7683d);
    d.shape({{-3,-71},{52,-71},{38,2},{1,6}},fade(0x411a21,72));
    d.oval(0,-72,53,10,0x986441);
    d.oval(0,-72,45,7,0x503b2e);
    d.round(-55,-72,110,14,4,hq?0xd39550:0xffdda3);
    d.box(-53,-59,106,3,0x965133);
    d.surface={};
}

void mail(Drawing& d,float x,float y) {
    d.surface={{x,y},{1,0},{0,1}};
    d.oval(28,67,140,14,fade(0x2c1a1a,74));
    d.round(-105,20,201,49,6,0x65372b);
    d.quad({-87,7},{78,7},{97,46},{-105,46},0x75482a,0xb76e3b);
    // Rear folders and divider tabs.
    for(int i=0;i<3;++i) {
        float xx=-80+i*4.f,yy=-55+i*15.f;
        Paint paper=i==0?0x32665e:i==1?0xd99241:0xeeb764;
        d.round(xx+6+i*39.f,yy-8,52,21,6,paper);
        d.round(xx,yy,157,90,5,paper);
        d.box(xx+6,yy+5,142,2,fade(0xfffae1,157));
    }
    d.surface={{x-68,y-30},{.98f,-.101f},{.04f,1}};
    d.round(0,0,143,86,4,0xdca16b);
    d.round(0,0,143,83,4,0xffe6ad);
    d.shape({{0,83},{71,16},{143,83}},0xfff2c9);
    d.shape({{0,1},{143,1},{71,54}},0xd99c60);
    d.shape({{0,0},{143,0},{71,49}},0xfff7da);
    d.oval(71,45,12,11,0xa73e2b);
    d.oval(70,43,8,7,0xe75e32);
    d.surface={{x,y},{1,0},{0,1}};
    d.grad(-105,37,201,30,0xda8a47,0x965133);
    d.box(-105,37,201,3,0xffce78);
    d.round(-32,43,54,17,3,0x74432c);
    d.round(-31,43,52,15,3,0xe6ac57);
    d.box(-23,47,36,7,0xffecba);
    d.surface={};
}

void display(Drawing& d,const std::vector<float>& money,bool hq) {
    d.oval(890,437,191,21,fade(0x110f1a,79));
    d.grad(827,371,68,60,0x292e36,0x87918a);
    d.box(842,373,3,51,0xaab3ad);
    d.quad({784,411},{943,411},{959,439},{769,439},0x949c9a,0x40525a);
    d.box(769,437,190,6,0x112833);d.box(770,437,188,2,0xc3c9b9);
    d.round(697,206,325,190,12,0x071c27);
    d.round(694,204,325,187,11,hq?0xc99b63:0x7f9997);
    d.round(696,206,321,182,10,0x0d2635);
    d.grad(704,215,305,155,0x1a4759,0x122f43);
    d.box(705,215,28,155,0x102634);
    d.oval(719,230,6,6,0xffc468);
    for(int j=0;j<6;++j) d.round(714,249+16.f*j,10,7,2,j==0?0x6ec3ba:0x427687);
    d.box(742,228,60,3,0xc9d8cd);d.box(743,235,39,2,0x6b99a2);
    d.box(742,246,190,111,0x123445);
    for(int i=0;i<5;++i) d.box(749,258+22.f*i,173,1,0x2c5565);
    if(!money.empty()) {
        auto limits=std::minmax_element(money.begin(),money.end());
        const float low=std::min(*limits.first,0.f),high=std::max(*limits.second,0.f);
        const float step=166.f/money.size(),range=std::max(1.f,high-low);
        float px=0,py=0;
        for(size_t j=0;j<money.size();++j) {
            float x=753+step*(j+.5f),y=343-(money[j]-low)*72/range;
            float zero=343+low*72/range,b=std::min(32.f,step*.64f);
            d.grad(x-b/2,std::min(zero,y),b,std::abs(zero-y),money[j]>=0?0x55c9ab:0xef956d,0x256670);
            if(j) d.stroke(px,py,x,y,2.1f,0xffcb74);
            d.oval(x,y,3.5f,3.5f,0xffd383);
            px=x;py=y;
        }
    }
    d.arc(971,263,20,20,0,pi*2,8,0x34586a);
    d.arc(971,263,20,20,-pi/2,0,8,0xf5bb65);
    d.arc(971,263,20,20,.1f,pi*.9f,8,0x61bba8);
    for(int i=0;i<4;++i) {
        d.round(944,301+14.f*i,7,7,2,i?0x5ac3ac:0xf6c779);
        d.box(958,303+14.f*i,40,2,0x64919d);
    }
    d.shape({{704,215},{842,215},{739,370},{704,370}},fade(0xffffdf,14));
    d.shape({{850,215},{890,215},{793,370},{746,370}},fade(0xffebba,12));
    d.oval(857,380,3,3,0xa3bbb4);d.oval(995,380,2,2,0x83edcf);
    // Keyboard with a separate space bar.
    d.surface={{718,457},{1,0},{.08f,.79f}};
    d.round(4,5,237,65,6,fade(0x07101c,130));
    d.round(0,0,237,62,6,0x869592);
    d.round(0,0,237,57,6,hq?0x455960:0xe1d8bd);
    for(int j=0;j<4;++j) for(int i=0;i<15;++i) {
        if(j==3 && i>3 && i<10) continue;
        d.round(7+15.f*i,5+12.5f*j,j==3&&i==3?102.f:12.f,10,1.6f,hq?0x20313a:0x829799);
    }
    d.surface={};
}

void contract(Drawing& d) {
    d.surface={{408,432},{.99f,.064f},{-.22f,.86f}};
    d.round(16,17,311,238,10,fade(0x071320,108));
    d.round(0,0,312,238,8,0x9d5429);
    d.round(0,-13,106,38,7,0xe49840);
    d.round(0,-4,312,232,9,0xffbd54);
    d.round(0,-4,312,19,6,0xf7a742);
    d.round(8,19,296,203,6,0xffd274);
    d.box(10,36,288,3,0xd8954d);
    d.round(32,12,241,212,3,0xbc813f);
    d.round(34,8,241,212,3,0xffe6ac);
    d.round(37,4,241,212,3,0xfff6d9);
    d.box(50,12,215,1,0xbea675);
    d.box(50,63,215,2,0xb9ac82);
    d.box(54,25,34,29,0x1f625a);
    d.shape({{59,48},{70,29},{70,48}},0xffdf8c);
    d.shape({{73,48},{73,35},{84,48}},0xfff0b4);
    d.box(97,27,96,7,0x305452);d.box(97,40,61,4,0xa49274);
    d.box(204,29,49,4,0xd5ba83);d.box(224,39,29,4,0xd5ba83);
    for(int i=0;i<7;++i) {
        float y=77+i*12.f;
        d.box(57,y,i==5?94.f:148.f,3,i%3?0xc6bc9d:0x91aaa1);
        d.box(224,y,30,3,0xa7997a);
    }
    d.box(56,187,85,1.5f,0xa19470);
    d.box(56,193,48,2,0xc6bfa5);
    d.arc(225,178,24,23,0,2*pi,2.4f,0xb95137);
    d.arc(225,178,19,18,0,2*pi,1,0xb95137);
    d.shape({{213,184},{223,166},{223,184}},0xc45638);
    d.shape({{227,184},{227,172},{236,184}},0xc45638);
    d.round(19,-3,14,51,6,0xbe7f35);
    d.round(21,-3,10,48,5,0xffde8b);
    d.round(24,0,4,41,2,0xb17028);
    // Fountain pen across the right edge of the folio.
    d.surface={{727,498},{.84f,.41f},{-.58f,.81f}};
    d.round(7,4,17,170,8,fade(0x241822,91));
    d.round(0,0,16,162,8,0x112737);d.box(3,6,2,151,0x587479);
    d.box(-1,12,18,5,0xefba64);d.box(-1,62,18,6,0xf1be61);
    d.box(4,13,4,40,0xffdc88);
    d.shape({{1,155},{15,155},{8,177}},0xfac265);
    d.stroke(8,165,8,177,1.6f,0x554033);
    d.surface={};
}

void ledger(Drawing& d,bool hq) {
    d.surface={{965,470},{.99f,-.12f},{.29f,.82f}};
    d.round(8,8,224,218,11,fade(0x3f2120,99));
    d.round(0,0,224,212,9,0x321e20);
    d.round(2,-3,219,210,8,0xf1c181);
    d.round(0,-11,223,212,9,hq?0x6e3432:0x274652);
    d.round(3,-9,219,206,7,hq?0x8a4734:0x376671);
    d.box(19,-9,5,205,0x152c36);
    d.box(32,0,180,2,0xffbd65);d.box(32,183,180,2,0xffbd65);
    d.box(205,-8,7,205,0x1e3641);
    // Calculator and the open bill.
    d.round(29,6,107,164,7,0x192b32);
    d.round(29,2,107,161,7,0x455960);
    d.round(38,12,89,32,4,0x172a2c);
    d.box(41,15,83,25,0xb5c6a6);
    d.round(109,19,11,17,2,0x334e43);
    d.round(111,21,7,13,1,0xb5c6a6);
    for(int i=0;i<4;++i) for(int j=0;j<5;++j) {
        d.round(37+i*23.f,53+j*21.f,19,18,2,0x26313c);
        d.round(37+i*23.f,51+j*21.f,19,17,2,i==3?0xf9904b:j==0?0x9dbab0:0xf2dbaf);
        d.box(44+i*23.f,58+j*21.f,5,2,0x695745);
    }
    d.box(142,19,54,136,0xffefbc);
    for(int i=0;i<12;++i) {
        d.box(146,29+i*9.f,22,2,0xc7a677);
        d.box(175,29+i*9.f,15,2,0xb19267);
    }
    d.arc(170,139,10,10,0,2*pi,2,0xc85637);
    d.surface={};
}

void cup(Drawing& d,float x,float y,bool hq) {
    d.surface={{x,y},{1,0},{0,1}};
    d.oval(24,62,72,18,fade(0x381d23,85));
    d.oval(0,55,64,20,0xc39162);
    d.oval(0,52,64,21,0xffedbb);
    d.oval(0,50,50,16,0xe4bd8c);
    d.arc(35,25,20,18,-2,2,10,0xffe1a5);
    d.arc(35,27,20,18,-2,2,3,0xc99565);
    d.oval(0,47,31,11,hq?0xac763d:0xddad72);
    d.quad({-40,0},{40,0},{30,50},{-30,50},hq?0x28424b:0xffedc4,hq?0x141e2d:0xd7a86d);
    d.shape({{-30,0},{-19,0},{-16,49},{-24,45}},fade(0xffffdd,138));
    d.oval(0,0,40,13,0xffedbe);
    d.oval(0,1,34,10,0x703826);
    d.oval(0,3,31,8,0x47261f);
    d.arc(0,3,28,6,1.3f,3.1f,2,0xaf6c37);
    d.surface={};
}
} // namespace

void Renderer::officeScene(Rect a,bool hq,float time,const std::vector<float>& balances) {
    a.y+=offsetY_;
    ScenePass pass(renderer_,sceneBuffer_,a,density_);
    harbor({a.x,a.y-43*a.h/720-offsetY_,a.w,500*a.h/720},time,hq);
    Drawing d(renderer_,sceneGeometry_,a,1280,720,10500);
    // Window casing, sill and a sliver of reflected sunlight on the glass.
    d.shape({{365,0},{555,0},{770,353},{705,353}},fade(0xffedbe,29));
    d.shape({{576,0},{600,0},{833,346},{809,346}},fade(0xfff6cf,22));
    for(float x:{79.f,301.f,635.f,1045.f,1253.f}) {
        d.box(x-4,0,24,359,0x122b36);
        d.box(x,0,13,350,hq?0x2a3944:0x597173);
        d.box(x+12,0,3,350,hq?0xcc8651:0xffcf87);
    }
    d.box(0,0,1280,67,0x172d39);
    d.box(0,67,1280,8,0x31525a);d.box(0,75,1280,3,0xe0aa6a);
    d.box(0,331,1280,31,0x21414a);
    d.box(0,332,1280,4,0xffce88);
    d.box(0,344,1280,5,0x5c6050);
    d.grad(0,350,1280,13,0x4c372d,0xc5854d);
    desktop(d,hq);
    if(hq) {
        for(int i=0;i<6;++i) {
            float x=125+i*32.f;
            d.round(x,197+i*7.f,31,170-i*7.f,3,i%2?0x753c2f:0x183c49);
            d.box(x+2,236+i*7.f,27,4,0xc59653);
            d.box(x+2,336,27,4,0xc59653);
        }
        // Brass corporate award on a two-tier base.
        d.round(443,346,73,17,3,0x352729);d.round(453,336,53,12,3,0xe5ad54);
        d.shape({{451,331},{477,263},{478,332}},0xffce64);
        d.shape({{481,287},{508,331},{481,331}},0xca793b);
    }
    plant(d,1197,374,hq?1.13f:.94f,hq);
    lamp(d,hq);
    mail(d,551,hq?358.f:344.f);
    display(d,balances,hq);
    contract(d);
    ledger(d,hq);
    cup(d,hq?1060.f:1083.f,hq?396.f:363.f,hq);
    if(hq) d.grad(0,360,663,290,fade(0xffb04b,40),fade(0xffa04b,0));
    d.grad(0,646,1280,74,fade(0x082433,0),fade(0x082433,153));
}
} // namespace gui
