#include "renderer.hpp"
#include <cmath>

namespace gui {
// All icons share a 24-unit grid. These paths stay independent of installed system fonts.
void Renderer::icon(Icon id,float cx,float cy,float diameter,Color c) {
    if(id==Icon::None) return;
    const float s=diameter/24, x=cx-diameter/2,y=cy-diameter/2;
    const float pen=1.85f*s;
    auto path=[&](std::initializer_list<float> xy) {
        const float* v=xy.begin();
        while(v+2<xy.end()) {
            line(x+v[0]*s,y+v[1]*s,x+v[2]*s,y+v[3]*s,c,pen);
            v+=2;
        }
    };
    auto box=[&](float a,float b,float w,float h,float r=2) {
        round(x+a*s,y+b*s,w*s,h*s,r*s,c,pen);
    };
    auto ring=[&](float a,float b,float r) {dot(x+a*s,y+b*s,r*s,c,pen);};
    auto spot=[&](float a,float b,float r) {dot(x+a*s,y+b*s,r*s,c);};
    auto flag=[&](float a,float b,float d,float e,float f,float g){
        triangle({x+a*s,y+b*s},{x+d*s,y+e*s},{x+f*s,y+g*s},c);
    };
    switch(id) {
    case Icon::None: break;
    case Icon::Search: ring(10,10,6.8f);path({15,15,21.5f,21.5f});break;
    case Icon::Sail: {
        const auto shade=c.a>220?theme::Honey:c;
        path({3,18,3,6,12,16,21,6,21,18});
        flag(12,2.5f,8,5,12,9);
        flag(12,2.5f,16,5,12,9);
        line(x+2*s,y+21*s,x+22*s,y+21*s,shade,s);
        path({7,14,7,18}); path({17,14,17,18}); break;
    }
    case Icon::Home:
        path({2,11,12,2,22,11});path({5,9,5,21,10,21,10,15,14,15,14,21,19,21,19,9});break;
    case Icon::Desk:
        path({2,15,22,15});path({5,15,5,22});path({19,15,19,22});
        path({3,12,7,6,10,8,6,14});path({6,5,9,2,13,6,10,9});box(14,7,7,5,1);path({17.5,12,17.5,15});break;
    case Icon::Screen:
        box(2,3,20,14);path({12,17,12,21});path({7,21,17,21});path({6,13,10,9,13,11,18,6});break;
    case Icon::Folder:
        path({2,18,2,5,9,5,11,8,21,8,21,11});path({2,19,5,11,23,11,20,20,2,20,2,18});break;
    case Icon::People:
        ring(9,7,4);path({2,21,2,19,4,15,8,14,11,14,15,16,16,19,16,21});
        path({15,3,18,4,19,7,18,10,16,11});path({17,14,20,15,22,18,22,21});break;
    case Icon::Person:
        ring(12,7,4);path({4,21,5,17,8,15,12,14,16,15,19,17,20,21});break;
    case Icon::Buildings:
        path({1,21,23,21});box(4,3,10,18,1);path({14,9,20,9,20,21});
        for(int i=7;i<19;i+=4) {path({7,float(i),11,float(i)});if(i>9)spot(17,float(i+1),1);}break;
    case Icon::Report:
        box(4,2,16,20);path({8,6,16,6});path({8,18,8,13});path({12,18,12,9});path({16,18,16,11});break;
    case Icon::Lab:
        path({8,2,16,2});path({10,2,10,9,3,20,4,21,20,21,21,20,14,9,14,2});
        path({7,14,17,14});spot(13,17,1.3f);break;
    case Icon::Book:
        path({12,6,7,4,2,4,2,19,7,19,12,21,17,19,22,19,22,4,17,4,12,6,12,21});break;
    case Icon::Plus: path({12,4,12,20});path({4,12,20,12});break;
    case Icon::Minus: path({4,12,20,12});break;
    case Icon::Close: path({5,5,19,19});path({19,5,5,19});break;
    case Icon::Check: path({3,12,9,18,21,5});break;
    case Icon::Up: path({5,15,12,8,19,15});break;
    case Icon::Down: path({5,9,12,16,19,9});break;
    case Icon::Left: path({15,5,8,12,15,19});break;
    case Icon::Right: path({9,5,16,12,9,19});break;
    case Icon::Arrow: path({3,12,21,12});path({13,4,21,12,13,20});break;
    case Icon::Play: flag(6,3,21,12,6,21);break;
    case Icon::Fast: flag(3,4,13,12,3,20);flag(13,4,23,12,13,20);break;
    case Icon::More: spot(5,12,1.6f);spot(12,12,1.6f);spot(19,12,1.6f);break;
    case Icon::Wallet: box(2,7,19,14);path({2,9,2,6,16,2,16,7});box(14,11,8,6);spot(17,14,1);break;
    case Icon::In: path({4,4,4,19,19,19});path({20,4,4,19});break;
    case Icon::Out: path({4,5,20,5,20,20});path({20,5,4,20}); break;
    case Icon::Bills:
        path({4,22,4,3,20,3,20,22,16,19,12,22,8,19,4,22});path({8,8,16,8});path({8,13,14,13});break;
    case Icon::Calendar:
        box(3,5,18,16);path({7,2,7,8});path({17,2,17,8});path({3,10,21,10});spot(8,15,1.3f);spot(13,15,1.3f);break;
    case Icon::Clock: ring(12,12,9.5);path({12,6,12,12,17,15});break;
    case Icon::Box:
        path({12,2,22,7,22,17,12,22,2,17,2,7,12,2});path({2,7,12,12,22,7});
        path({12,12,12,22});path({7,4,17,9,17,13});break;
    case Icon::Sun: case Icon::Gear:
        ring(12,12,id==Icon::Sun?5.f:8.f);
        if(id==Icon::Gear) ring(12,12,3);
        for(int i=0;i<8;++i) {
            const float a=i*.785398f, u=std::cos(a),v=std::sin(a);
            path({12+8*u,12+8*v,12+11*u,12+11*v});
        }
        break;
    case Icon::Sliders:
        path({2,7,6,7});ring(9,7,3);path({12,7,22,7});path({2,17,12,17});ring(15,17,3);path({18,17,22,17});break;
    case Icon::Mail: box(2,5,20,15);path({3,6,12,13,21,6});break;
    case Icon::Pencil: path({3,21,4,16,17,3,21,7,8,20,3,21});path({14,6,18,10});break;
    case Icon::Bolt: path({14,1,4,14,11,14,10,23,20,10,13,10,14,1});break;
    case Icon::Link: path({9,9,15,3,19,3,21,5,21,9,15,15});path({9,9,3,15,3,19,5,21,9,21,15,15});path({8,16,16,8});break;
    case Icon::Coin: ring(12,12,10);path({8,7,12,12,16,7});path({12,11,12,18});path({8,12,16,12});path({8,15,16,15});break;
    case Icon::Flag: path({5,22,5,3,12,3,14,5,21,5,21,14,14,14,12,12,5,12});break;
    case Icon::Trophy: path({6,3,18,3,17,12,14,15,10,15,7,12,6,3});path({6,6,2,6,3,11,8,13});
        path({18,6,22,6,21,11,16,13});path({12,15,12,21});path({7,21,17,21});break;
    case Icon::Info: ring(12,12,9.5f);spot(12,7,1.2f);path({12,11,12,18});break;
    case Icon::Alert: path({2,21,12,3,22,21,2,21});spot(12,17,1);path({12,9,12,14});break;
    case Icon::Help: ring(12,12,9.5f);path({9,9,10,7,13,7,15,9,14,11,12,12,12,14});spot(12,17,1.1f);break;
    case Icon::Lock: box(5,10,14,11);path({8,10,8,6,9,4,12,3,15,4,16,6,16,10});path({12,14,12,17});break;
    case Icon::Save: box(3,3,18,18);box(7,3,9,6,1);box(7,14,10,7,1);break;
    case Icon::Full: path({3,9,3,3,9,3});path({15,3,21,3,21,9});path({3,15,3,21,9,21});path({15,21,21,21,21,15});break;
    case Icon::Refresh: path({4,4,4,10,10,10});path({20,20,20,14,14,14});
        path({4,10,8,4,14,3,19,6,21,10});path({20,14,17,19,11,21,6,19,3,14});break;
    case Icon::Branch: ring(6,5,2.5);ring(18,5,2.5);ring(6,19,2.5);path({6,8,6,16});path({18,8,18,11,15,14,6,14});break;
    case Icon::Globe: ring(12,12,9.5f);path({2,12,22,12});path({12,2,8,8,8,16,12,22,16,16,16,8,12,2});break;
    case Icon::Chart: path({3,3,3,21,22,21});path({7,16,12,10,16,13,22,5});path({16,5,22,5,22,10});break;
    case Icon::List:
        for(float yy:{5.f,12.f,19.f}) {spot(4,yy,1.35f);path({8,yy,21,yy});}break;
    case Icon::Archive: box(2,3,20,5,1);box(4,8,16,13,1);path({9,12,15,12});break;
    case Icon::Pin: path({12,22,5,13,4,8,7,4,12,2,17,4,20,8,19,13,12,22});ring(12,9,3);break;
    case Icon::Briefcase: box(2,7,20,14);path({8,7,8,3,16,3,16,7});path({2,12,12,15,22,12});path({12,13,12,17});break;
    case Icon::Balance: path({12,2,12,21});path({7,21,17,21});path({3,6,21,6});path({5,6,1,15,9,15,5,6});path({19,6,15,15,23,15,19,6});break;
    case Icon::Bank: path({1,8,12,2,23,8,1,8});path({2,21,22,21});for(float a:{5.f,12.f,19.f}) path({a,10,a,19});break;
    case Icon::Exit: path({12,3,4,3,4,21,12,21});path({9,12,22,12});path({16,6,22,12,16,18});break;
    case Icon::Scale: path({1,20,9,3,16,20});path({4,14,13,14});path({15,10,22,10});path({18,10,18,21});break;
    case Icon::Hand: path({3,12,10,19,18,19,22,14,22,10,12,8,12,3,9,3,9,15,5,10,3,12});break;
    }
}
} // namespace gui
