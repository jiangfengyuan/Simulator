#include "isometric.hpp"

namespace gui {
namespace iso {

void Iso::tree(float u,float v,float z,float size,int type) {
    Point a=p(u,v,z);
    float k=view.k*size;
    d.oval(a.x+size*view.k*10,a.y+1,22*k,7*k,fade(0x123c46,53),13);
    d.oval(a.x+2*k,a.y,11*k,4*k,fade(0x173d39,73),12);
    d.stroke(a.x,a.y,a.x,a.y-30*k,4.3f*k,0x745436);
    d.stroke(a.x-k,a.y-2*k,a.x-k,a.y-30*k,1.4f*k,0xf3b060);
    Paint dark=type==3?0xaf5932:type==1?0x28765a:0x13594e;
    Paint main=type==3?0xe48734:type==1?0x6faa48:0x308765;
    Paint bright=type==3?0xffbe56:type==1?0xb6ce54:0x72b96a;
    if(type==2) {
        for(int i=0;i<3;++i) {
            float y=a.y-(13+11*i)*k,b=(16-3*i)*k;
            d.shape({{a.x,y-28*k},{a.x+b,y},{a.x,y+6*k},{a.x-b,y}},dark);
            d.shape({{a.x,y-28*k},{a.x,y+3*k},{a.x-b,y}},i==2?bright:main);
        }
        return;
    }
    auto blob=[&](float x,float y,float r,Paint color) {
        d.oval(a.x+k*x,a.y+k*y,r*k,r*1.12f*k,color,13);
    };
    blob(1,-28,16,dark);blob(7,-36,13,dark);
    blob(-8,-31,11,main);blob(-4,-40,13,main);blob(5,-37,11,main);
    blob(-7,-43,9,bright);blob(-12,-36,6,bright);
    blob(6,-31,4,mix(main,dark,.44f));blob(0,-48,4,bright);
    if(size>.9f) blob(-9,-46,3,mix(bright,0xffef94,.54f));
}
void Iso::hedge(float u,float v,float z,float w,float h) {
    shade(u,v,z,w,h,6,41);
    prism(u,v,z,w,h,8,0x9dc953,0x418752,0x2c6949);
    float length=std::max(w,h);
    for(float i=3;i<length;i+=7)
        tile(u+(w>h?i:1),v+(w>h?1:i),z+8,2.9f,3.1f,0xbad462);
}
void Iso::planters(float u,float v,float z,float w,float h) {
    block(u,v,z,w,h,4,0xdaa574);
    hedge(u+1,v+1,z+4,w-2,h-2);
    for(int i=0;i<7;++i)
        disc(u+2+(w-4)*i/7.f,v+2+(h-4)*(i*3%7)/7.f,z+13,2,i%2?0xff7950:0xffdc75,8);
}
void Iso::light(float u,float v,float z,float h) {
    line({u,v,z},{u+18,v-6,z},1.5f,fade(0x00283f,48));
    post(u,v,z,2.4f,3,ink);line({u,v,z},{u,v,z+h},2,slate);
    post(u,v,z+h-1,4,6,0xffcf62);post(u,v,z+h+5,4.5f,1.5f,slate);
}
void Iso::person(float u,float v,float z,Paint coat,float scale,bool seated) {
    const Point a=p(u,v,z);
    const float k=scale*view.k;
    d.surface={{a.x,a.y},{k,0},{0,k}};
    d.oval(1,0,5,2,fade(0x162f40,85),10);
    const float gait=seated?0:std::sin(time*5+u*.21f)*1.1f;
    for(float sign:{-1.f,1.f}) {
        if(seated) {
            d.stroke(sign,-6,sign+3,-5,1.9f,ink);
            d.stroke(sign+3,-5,sign+3.6f,-1,1.6f,ink);
            d.oval(sign+4,-1,1.25f,.65f,ink,8);
        } else {
            d.stroke(sign,-7,sign*(1.1f+gait),0,1.9f,ink);
            d.oval(sign*(1.1f+gait)-.35f,-.4f,1.25f,.65f,ink,8);
        }
    }
    d.round(-2.7f,-12,5.4f,6.8f,1.5f,coat);
    d.box(-2.5f,-11,1.2f,5,fade(0xfffbcb,83));
    if(seated) {
        const float reach=.32f*std::sin(time*4.7f+u);
        d.stroke(-2.4f,-11,-3,-7.5f,1.5f,coat);
        d.stroke(2.4f,-11,3.3f,-8.7f,1.5f,mix(coat,ink,.3f));
        d.stroke(3.3f,-8.7f,6.8f,-9.8f+reach,1.4f,coat);
        d.oval(7,-9.8f+reach,1,.8f,0xe99969,9);
    } else {
        d.stroke(-2.4f,-11,-3-gait,-6.4f,1.3f,coat);
        d.stroke(2.4f,-11,3+gait,-6.4f,1.3f,mix(coat,ink,.3f));
    }
    d.oval(0,-14.6f,2.45f,2.95f,0xe99969,11);
    d.oval(.3f,-16,2.75f,2.2f,0x422f32,11);
    d.box(1.1f,-16,1.8f,3,0x422f32);
    d.surface={};
}

void Iso::car(float u,float v,float z,Paint color,bool across,bool van) {
    const float w=across?14.f:van?36.f:30.f,h=across?(van?36.f:30.f):14.f;
    shade(u-1,v-1,z,w+3,h+3,4,64);
    block(u,v,z+2,w,h,7,color);
    float x=u+(across?1:5),y=v+(across?5:1);
    prism(x,y,z+9,across?12.f:19.f,across?19.f:12.f,5,mix(color,0xffeac0,.3f),0x2b5162,0x17394c);
    front(x+2,y+(across?19.f:12.f),z+10,across?7.f:14.f,1.1f,0x9bd0ce);
    if(van) {
        prism(u,v,z+7,across?w:23,across?23:h,12,0xfff9db,0xe8b470,0xc07240);
        front(u+2,v+(across?23.f:h),z+11,across?9.f:19.f,3,brick);
    }
    for(float ratio:{.23f,.78f}) {
        auto q=p(u+w*ratio,v+h,z+3);
        if(across) q=p(u+w,v+h*ratio,z+3);
        d.oval(q.x,q.y,3.4f*view.k,3.5f*view.k,ink,10);
        d.oval(q.x,q.y,1.4f*view.k,1.4f*view.k,0xe0dfc0,8);
        if(across) front(u+w*ratio-1.5f,v+h,z+6,3,2,0xffed9c);
        else side(u+w,v+h*ratio-1.5f,z+6,3,2,0xffed9c);
    }
}
void Iso::fountain(float u,float v,float z,float radius) {
    disc(u+4,v,z,radius+4,fade(ink,59));
    post(u,v,z,radius,6,0xdcc08e);
    disc(u,v,z+6,radius-4,0x198e9a);
    disc(u-1,v,z+6,radius-7,0x4fbfba);
    auto q=p(u,v,z+7);
    d.arc(q.x,q.y,radius*.75f*view.k,radius*.35f*view.k,.1f,2.8f,1.2f,0xb6ffdd);
    post(u,v,z+6,5,13,0xe9c583);
    post(u,v,z+19,radius*.44f,3,0xffde99);
    disc(u,v,z+22,radius*.36f,0x76d6d4);
    for(int j=0;j<5;++j) {
        float a=j*pi*.4f+.2f;
        float rad=radius*(.63f+.02f*j);
        Point prev=p(u,v,z+24);
        for(int i=1;i<9;++i) {
            float t=i/8.f;
            auto end=p(u+rad*.72f*t*std::cos(a),v+rad*.72f*t*std::sin(a),
                       z+24+12*t-(30+std::sin(time*2+j))*t*t);
            d.stroke(prev.x,prev.y,end.x,end.y,1.6f*view.k,fade(0xfffdda,198));
            prev=end;
        }
    }
    post(u,v,z+21,2.7f,15,0xffe5b5);
    disc(u,v,z+36,4,0xffdf75);
}

void Iso::windows(float u,float v,float z,float w,float h,float height,int floors,int bays,bool warm) {
    const float storey=height/floors,wx=(w-6)/bays,wy=(h-6)/bays;
    const float gh=std::max(3.f,storey-5);
    for(int j=0;j<floors;++j) {
        float a=z+storey*j+2;
        front(u+2,v+h,a,w-4,gh,0x2f626e);
        side(u+w,v+2,a,h-4,gh,0x1b475e);
        for(int i=0;i<bays;++i) {
            float xx=u+3+i*wx,yy=v+3+i*wy;
            bool lit=warm && (i+j*11)%4==0;
            Paint near=lit?0xffc266:mix(0x499ba0,0x9ed9ce,.13f*((i+j)%6));
            Paint far=(warm && (i+3*j)%5==2)?0xffab4f:mix(0x275674,0x458697,.2f*((i+j*4)%6));
            front(xx,v+h,a+1,wx-1.8f,gh-2,near);
            side(u+w,yy,a+1,wy-1.8f,gh-2,far);
            if(wx>10 && gh>7) {
                d.shape({p(xx,v+h,a+gh-1),p(xx+wx*.6f,v+h,a+gh-1),
                         p(xx+wx-2,v+h,a+1.5f),p(xx+wx*.72f,v+h,a+1.5f)},fade(0xe3ffe8,52));
                side(u+w,yy,a+1,wy-2,1.3f,fade(0x84d1cf,116));
            }
        }
    }
}
void Iso::building(float u,float v,float z,float w,float h,float height,Paint wall,int floors,int bays) {
    block(u,v,z,w,h,height,wall);
    windows(u,v,z+2,w,h,height-4,floors,bays,true);
    prism(u-1.5f,v-1.5f,z+height,w+3,h+3,3.4f,0xfff2cd,wall,mix(wall,slate,.43f));
    tile(u+2,v+2,z+height+3.5f,w-4,h-4,mix(wall,slate,.25f));
    tile(u+6,v+6,z+height+3.5f,w-9,h-9,mix(wall,0xe6dfc7,.45f));
}
void Iso::panels(float u,float v,float z,int count) {
    for(int i=0;i<count;++i) {
        float x=u+i*14.f;
        block(x,v,z,13,22,2,slate);
        tile(x+.7f,v+.7f,z+2,11.6f,20.6f,0x34618c);
        for(int j=1;j<4;++j) tile(x+1,v+5.5f*j,z+2,11,.65f,0xa8ccc5);
        tile(x+6,v+1,z+2,.65f,20,0x92c0c5);
    }
}
void Iso::awning(float u,float v,float z,float w,float h,Paint stripe) {
    int n=std::max(3,int(w/7));
    for(int i=0;i<n;++i) {
        float x=u+w*i/n,dx=w/n;
        Paint color=i%2?0xfff0c2:stripe;
        d.shape({p(x,v,z),p(x+dx,v,z),p(x+dx,v+h,z-6),p(x,v+h,z-6)},color);
        front(x,v+h,z-11,dx,5,mix(color,brick,.33f));
    }
}
void Iso::packages(float u,float v,float z,float size,Paint color) {
    block(u,v,z,size,size*.8f,size*.78f,color);
    tile(u+size*.43f,v,z+size*.78f,size*.18f,size*.8f,0xffdc8c);
    front(u+size*.43f,v+size*.8f,z+size*.47f,size*.18f,size*.31f,0xffe3a4);
    side(u+size,v+size*.35f,z+size*.13f,size*.29f,size*.2f,0xffefc5);
}
} // namespace iso
} // namespace gui
