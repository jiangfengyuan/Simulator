#include "drawing.hpp"

namespace gui {
using namespace drawing;
namespace {

void cloud(Drawing& d,float x,float y,float k,Paint light,Paint shade) {
    d.surface={{x,y},{k,0},{0,k}};
    d.shape({{-126,2},{-20,-9},{70,-9},{155,2}},light);
    d.oval(-21,-9,38,13,light);
    d.oval(19,-18,32,21,light);
    d.oval(45,-8,36,11,light);
    d.oval(84,-4,25,6,light);
    d.oval(22,-4,34,9,shade);
    d.oval(47,-2,27,6,shade);
    d.shape({{-84,3},{28,-3},{134,2}},shade);
    d.box(-178,12,138,1.6f,light);
    d.box(75,18,84,1.3f,light);
    d.surface={};
}

void hills(Drawing& d,float height,float amplitude,Paint color,Paint bright,int seed) {
    Pattern rng(seed);
    float y=height;
    for(float x=-8;x<1280;) {
        const float w=rng.range(9,39),h=height+amplitude*(.51f*std::sin((x+seed)*.021f)+
            .3f*std::sin((x+seed)*.008f)+rng.range(-.18f,.17f));
        d.quad({x,y},{x+w,h},{x+w,415},{x,415},color,bright);
        if(y-h>6) d.shape({{x,y},{x+w,h},{x+3,y+11}},fade(bright,132));
        y=h;x+=w;
    }
}

void tower(Drawing& d,float x,float y,float w,int kind,bool dusk) {
    const float base=410,h=base-y;
    Paint sun=dusk?0xd89173:0xffc181,face=dusk?0x694f68:0x507887,side=dusk?0x344361:0x275469;
    if(kind%2) { face=mix(face,sun,.23f);side=mix(side,face,.2f); }
    const float edge=w*.26f;
    if(kind==2) {
        d.box(x+w/2-1,y-68,2,69,side);
        d.box(x+w/2-4,y-35,8,36,face);
        d.oval(x+w/2,y-68,2,2,0xffbd80);
        for(int i=0;i<3;++i) {
            d.box(x+w*(.13f+.1f*i),y-12-i*10,w*(.74f-.2f*i),14,side);
            d.box(x+w*(.13f+.1f*i),y-12-i*10,edge*.5f,14,sun);
        }
    } else if(kind==3) {
        d.shape({{x,y+1},{x+w*.75f,y-43},{x+w,y+1}},side);
        d.shape({{x,y+1},{x+w*.75f,y-43},{x+edge,y+1}},sun);
        d.box(x+w*.75f-1,y-66,2,46,side);
    } else {
        d.box(x+w*.12f,y-10,w*.63f,11,side);
        d.box(x+w*.1f,y-6,w*.2f,6,sun);
    }
    d.grad(x,y,w,h,face,mix(face,0x97aaad,.2f));
    d.grad(x,y,edge,h,sun,mix(face,sun,.3f));
    d.box(x+w*.73f,y,w*.27f,h,side);
    d.box(x,y,w,3,sun);
    if(kind==1 || kind==3) {
        for(float u=3;u<w;u+=6) d.box(x+u,y+2,1.4f,h-2,fade(side,177));
        for(float v=y+29;v<base;v+=35) d.box(x,v,w,2.4f,fade(side,142));
    } else {
        Pattern rng{static_cast<std::uint32_t>(x)};
        for(float v=y+8;v<base;v+=9) {
            d.box(x+2,v,edge-4,3.7f,fade(face,145));
            d.box(x+edge+2,v,w-edge-4,4.7f,fade(side,198));
            for(float u=edge+2;u<w-4;u+=6)
                if(rng.next()<(dusk?.28f:.075f)) d.box(x+u,v,3,3,0xffcf86);
        }
    }
    d.box(x+edge,y,2,h,fade(0xffebba,175));
    d.box(x+w-2,y,2,h,side);
    d.shape({{x+edge,y+h*.51f},{x+w,y+h*.24f},{x+w,base},{x+edge,base}},fade(side,61));
}

void bridge(Drawing& d,float x,float y,float k,Paint c) {
    d.surface={{x,y},{k,0},{0,k}};
    for(float a:{0.f,183.f}) {
        for(int i=-6;i<=6;++i)
            d.stroke(a,-95.f+std::abs(i)*6,a+i*15,0,1.15f,fade(c,207));
        d.shape({{a-3,-111},{a+3,-111},{a+6,46},{a-6,46}},c);
        d.box(a-2,-108,1.8f,133,0xffcf86);
        d.box(a-10,23,20,9,c);
    }
    d.box(-147,-3,462,6,c);
    d.box(-147,-5,462,1.7f,0xffcd8d);
    for(int i=-3;i<8;++i) d.box(i*46.f,2,3,45,c);
    d.surface={};
}

void crane(Drawing& d,float x,float y,float scale,Paint paint) {
    d.surface={{x,y},{scale,0},{0,scale}};
    for(int n:{-1,1}) {
        d.stroke(0,-66,n*23.f,0,6,paint);
        d.box(n*23.f-6,-4,13,4,paint);
    }
    d.stroke(0,-66,0,-112,4,paint);
    d.stroke(-82,-74,34,-74,5,paint);
    d.stroke(-79,-75,0,-111,2.7f,paint);
    d.stroke(-38,-75,0,-111,1.6f,paint);
    d.stroke(0,-111,32,-75,2,paint);
    d.box(17,-85,21,13,paint);
    d.box(-8,-86,17,22,paint);
    d.box(-7,-85,10,5,0xf2a863);
    d.box(-64,-73,1.6f,35,paint);
    d.box(-67,-39,8,5,paint);
    d.box(-11,-36,23,4,paint);
    d.surface={};
}

void ship(Drawing& d,float x,float y,float k,bool ferry) {
    d.surface={{x,y},{k,0},{0,k}};
    d.oval(0,3,92,5,fade(0x153e50,146));
    d.shape({{-132,3},{98,-1},{144,4}},fade(0xffeac0,209));
    d.shape({{-70,-21},{88,-21},{66,1},{-62,1}},0x1b4250);
    d.shape({{-69,-13},{81,-13},{75,-9},{-68,-9}},0xeb8050);
    d.box(-62,-25,121,5,0x2e5360);
    if(ferry) {
        d.box(-54,-39,97,17,0xffeed0);
        d.box(-37,-52,69,15,0xffda9c);
        d.box(-45,-55,83,4,0x245066);
        d.box(-27,-69,14,16,0xb94e34);
        d.box(-27,-68,14,5,0x243e4b);
        d.box(15,-77,2,24,0x2c4656);
        d.box(17,-76,13,6,0xd46844);
        for(int j=0;j<10;++j) d.box(-49+j*9.f,-35,6,8,0x244757);
        for(int j=0;j<6;++j) d.box(-31+j*10.f,-49,7,7,0x285568);
        d.box(-56,-39,105,3,0xb7613e);
    } else {
        d.box(-59,-49,22,25,0xffe5b0);
        d.box(-63,-51,31,6,0x224456);
        d.box(-51,-63,3,14,0x1c4757);
        unsigned colors[]={0xc3543e,0x263e51,0xe7a769,0x529493};
        for(int i=0;i<4;++i) {
            d.box(-33+22.f*i,-37,21,12,colors[i]);
            if(i!=3) d.box(-33+22.f*i,-50,21,12,colors[3-i]);
        }
    }
    for(int i=0;i<4;++i)
        d.box(-64+18.f*i,8+3.f*i,131-30.f*i,2,fade(0x1a4053,122-i*22));
    d.surface={};
}

void palms(Drawing& d,float x,float y,int seed,float scale,Paint leaf,Paint edge) {
    Pattern rng(seed);
    d.surface={{x,y},{scale,0},{0,scale}};
    for(int i=0;i<13;++i) {
        const float u=rng.range(-115,122),v=rng.range(-96,-10),bend=rng.range(12,32);
        d.shape({{0,5},{u*.44f-8,v*.55f-bend},{u,v},{u*.44f+12,v*.42f-bend*.5f}},leaf);
        d.shape({{0,4},{u*.44f-7,v*.55f-bend},{u,v}},edge);
    }
    d.surface={};
}
} // namespace

void Renderer::harbor(Rect a,float time,bool evening) {
    a.y+=offsetY_;
    ScenePass pass(renderer_,sceneBuffer_,a,density_);
    Drawing d(renderer_,a,1280,720,27000);
    Paint sky=evening?0x27304e:0x428da0,haze=evening?0xe39881:0xffd194;
    Paint cloudLit=evening?0xd18a80:0xffe3b6,cloudDim=evening?0xb77073:0xffbd89;
    d.grad(0,0,1280,284,sky,haze);
    d.grad(0,284,1280,136,haze,evening?0xffc288:0xffedb3);
    const float sx=744,sy=212;
    d.glow(sx,sy,396,303,fade(0xffda8f,216),fade(0xffcc82,0));
    for(int i=0;i<3;++i) d.oval(sx,sy,86+15.f*i,86+15.f*i,fade(0xffefb0,22-i*4),68);
    d.oval(sx,sy,69,69,0xfff2bf,80);
    d.glow(sx,sy,68,68,0xfffbde,0xffefb6);
    for(int i=0;i<6;++i) {
        float v=i*8.f;
        d.box(sx-69,sy+19+v,140,1+i*.7f,fade(haze,131+i*17));
    }
    const float drift=std::sin(time*.035f)*34;
    cloud(d,180+drift,102,1.5f,cloudLit,cloudDim);
    cloud(d,467+drift,139,.94f,cloudLit,cloudDim);
    cloud(d,612+drift*.6f,226,.76f,cloudLit,cloudDim);
    cloud(d,930+drift*.4f,175,1.14f,cloudLit,cloudDim);
    cloud(d,1161+drift,74,1.42f,cloudLit,cloudDim);
    d.shape({{324,0},{397,0},{831,406},{770,410}},fade(0xffedc0,16));
    d.shape({{458,0},{570,0},{882,393},{846,393}},fade(0xffedc0,19));

    hills(d,304,67,evening?0xb17575:0xe0a476,haze,183);
    hills(d,341,62,evening?0x866177:0xb78f7a,haze,546);
    // A distant strip of apartments merges into the sunlit foothills.
    Pattern p(1293);
    for(float x=0;x<1280;) {
        float w=p.range(5,22),y=p.range(277,397)+std::max(0.f,120-std::abs(sx-x))*.36f;
        Paint c=mix(evening?0x664f69:0x889395,haze,p.next()*.58f);
        d.box(x,y,w,413-y,c);
        d.box(x,y,w*.28f,413-y,mix(c,haze,.4f));
        x+=w+p.range(1,4);
    }
    bridge(d,541,374,1.02f,evening?0x664a63:0x906563);
    tower(d,8,166,87,3,evening);
    tower(d,94,235,49,1,evening);
    tower(d,175,96,75,2,evening);
    tower(d,243,182,66,3,evening);
    tower(d,338,238,60,2,evening);
    tower(d,415,296,46,0,evening);
    tower(d,853,255,47,0,evening);
    tower(d,900,184,62,3,evening);
    tower(d,981,125,74,2,evening);
    tower(d,1056,217,57,0,evening);
    tower(d,1142,91,81,3,evening);
    tower(d,1228,198,62,1,evening);
    d.grad(0,255,1280,160,fade(haze,0),fade(haze,99));
    for(float x=0;x<1280;) {
        float w=p.range(13,53),y=p.range(330,397);
        if(x<475 || x>807) {
            Paint c=mix(evening?0x293851:0x396173,0x7b6e67,p.next()*.9f);
            d.box(x,y,w,416-y,c);
            d.box(x,y,w,3,0xffcf8a);
            for(float v=y+8;v<405;v+=9) d.box(x+3,v,w-6,3,fade(0xffcc80,evening?144:70));
        }
        x+=w+2;
    }
    d.box(0,404,1280,12,evening?0x32344d:0x415f68);
    // The water is layered as broad reflections, short ripples and small flares.
    d.grad(0,414,1280,306,evening?0x756676:0x71a09d,evening?0x132e43:0x175466);
    d.glow(sx,415,348,332,0xffc076,fade(0xf8c674,0));
    for(int j=0;j<450;++j) {
        float x=p.range(-40,1290),y=p.range(414,720),t=(y-400)*.003f;
        d.box(x+std::sin(time*.48f+j)*5,y,p.range(6,79),1+t*2,
              fade(j%3?0x093f57:0xffdfa0,int(p.range(18,68))));
    }
    for(int j=0;j<182;++j) {
        float y=p.range(415,703),x=sx+(p.next()-p.next())*(110+(y-415)*.42f),w=p.range(4,61);
        d.box(x-w/2+std::sin(time*.7f+j)*6,y,w,p.range(.9f,3.6f),
              fade(j%4?0xffeca9:0xffffff,int(118+68*std::sin(time*1.3f+j))));
    }
    d.box(0,416,1280,2,0xffd797);
    ship(d,496+43*std::sin(time*.038f),448,.65f,false);
    ship(d,819+33*std::sin(time*.04f),491+1.5f*std::sin(time*.72f),1.06f,true);
    // Working port on the near bank.
    Paint pier=evening?0x16293d:0x123d50;
    d.shape({{936,455},{1280,417},{1280,620},{1006,501}},pier);
    d.box(936,445,344,17,pier);
    d.box(936,445,344,3,0xffc16c);
    for(float x=945;x<1280;x+=26) d.box(x,460,7,20,pier);
    crane(d,999,445,.92f,0x8e4439);
    crane(d,1104,445,1.36f,0xa74735);
    crane(d,1248,444,1.73f,0x813733);
    unsigned cargo[]={0xd77544,0x396777,0x25847f,0xe5ac58,0x97473e};
    for(int i=0;i<8;++i) for(int j=0;j<(i+1)%3+1;++j) {
        float x=1018+i*36.f,y=427-j*18.f;
        d.box(x,y,35,17,cargo[(i+j)%5]);d.box(x,y,35,2,0xffce81);
        for(int n=0;n<6;++n) d.box(x+3+n*5.f,y+3,2,13,fade(pier,83));
    }
    // Foreground sailboat. A cream sun-facing sail and a cooler sail in shadow.
    float bx=615+std::sin(time*.079f)*15,by=607+std::sin(time*.88f)*2;
    d.surface={{bx,by},{1,0},{0,1}};
    d.oval(-2,9,120,8,fade(0x1b4c57,130));
    d.shape({{-90,-19},{87,-22},{52,4},{-56,4}},0x14394b);
    d.stroke(-86,-14,80,-17,5,0xee995d);
    d.box(-14,-175,3,160,pier);
    d.shape({{-10,-164},{-10,-38},{68,-36}},0xffedc4);
    d.shape({{-10,-164},{20,-56},{68,-36}},0xffdb91);
    d.shape({{-20,-138},{-20,-37},{-88,-29}},0xeee2be);
    d.shape({{-20,-138},{-65,-39},{-88,-29}},0xf7bc80);
    d.shape({{-11,-175},{15,-168},{-11,-162}},0xc6553f);
    d.shape({{-27,-32},{18,-32},{33,-19},{-43,-19}},0xa6553b);
    d.box(-23,-29,35,6,0xffdf9b);
    d.surface={};
    for(int j=0;j<7;++j) {
        float x=596.f+51*(j%4)+12*std::sin(time*.08f+j),y=99.f+(j*43)%59;
        float f=std::sin(time*1.6f+j)*2;
        d.shape({{x-10,y-4+f},{x-3,y-3},{x+1,y+2},{x-2,y+1}},pier);
        d.shape({{x-1,y+2},{x+4,y-4},{x+11,y-6+f},{x+5,y-2}},pier);
    }
    d.shape({{0,416},{357,454},{570,720},{0,720}},pier);
    d.shape({{1280,488},{1036,539},{810,720},{1280,720}},pier);
    for(float x=802;x<1340;x+=36) {
        float y=725-(x-802)*.42f;
        d.box(x,y,5,170,pier);
    }
    d.stroke(807,723,1301,516,10,pier);
    d.stroke(805,717,1301,510,2,0xffcd81);
    for(int i=0;i<5;++i) {
        palms(d,31+100.f*i,526+i*62.f,555+i,2.3f,pier,0x245261);
        palms(d,1262-i*69.f,556+i*54.f,91+i,1.7f,pier,0x30656a);
    }
}

void Renderer::wordmark(Rect area) {
    const float w=area.w,h=area.h,x=area.x,y=area.y;
    const int size=int(std::min(w*.335f,h*.81f)*100/textScale_);
    const float mid=y+h*.49f;
    for(int i=0;i<2;++i) {
        const float left=x+w*(.115f+i*.438f);
        for(int j=4;j>=0;--j)
            label(i?"海":"商",left+j*.55f,mid+j*1.8f,w*.34f,size,j==0?rgb(255,243,208):
                  j==1?rgb(225,172,90):rgb(18,50,61),Align::Center,true);
    }
    Drawing d(renderer_,{x,y+offsetY_,w,h},400,172);
    for(int i=0;i<3;++i) {
        float v=150+i*5.f;
        d.shape({{8+i*19.f,v},{133,v-5},{257,v+2},{394-i*21.f,v-7},{274,v+5},{129,v-2}},fade(0xffcf79,255-i*54));
    }
    d.shape({{195,84},{195,133},{168,136}},0xffebaf);
    d.shape({{200,101},{221,133},{200,133}},0xfcab55);
    d.shape({{166,139},{226,135},{215,144},{179,143}},0xffc667);
    d.box(353,22,2,26,0xffda8b);d.box(342,34,24,2,0xffda8b);
    d.shape({{353,23},{359,35},{353,46},{347,35}},0xffdf9d);
}
} // namespace gui
