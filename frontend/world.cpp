#include "isometric.hpp"
#include <vector>

namespace gui {
using namespace drawing;

const std::array<Market,8>& markets() {
    static const std::array<Market,8> list={{
        {"东亚","鹭湾市",1012,259,{{"retail","manufacturing","software"}}},
        {"东南亚","南屿市",944,373,{{"logistics","hospitality","food"}}},
        {"大洋洲","珊瑚港",1113,474,{{"mining","agriculture","sport"}}},
        {"欧洲","北峡市",638,171,{{"finance","research","education"}}},
        {"北美洲","松岭市",326,220,{{"telecom","media","health"}}},
        {"南美洲","海岬市",457,427,{{"energy","wholesale","environment"}}},
        {"非洲","金岸市",641,330,{{"construction","rental","personal"}}},
        {"西亚","白沙湾",814,267,{{"property","energy","logistics"}}}
    }};
    return list;
}
namespace iso {
namespace {
// Hand-set chart coordinates, intentionally schematic. Filling between each
// consecutive pair of latitude bands also handles non-convex coastlines.
using Coast=std::initializer_list<Point>;
void coast(Drawing& d,Coast pts,Paint land) {
    std::vector<float> levels;
    levels.reserve(pts.size());
    for(const auto p:pts) levels.push_back(p.y);
    std::sort(levels.begin(),levels.end());
    levels.erase(std::unique(levels.begin(),levels.end()),levels.end());
    auto edges=[&](float offset,Paint color,float weight) {
        auto q=*(pts.end()-1);
        for(auto p:pts) {
            d.stroke(q.x,q.y+offset,p.x,p.y+offset,weight,color);
            q=p;
        }
    };
    edges(7,0x133845,5);edges(4,0x357069,5);
    std::vector<std::pair<float,float>> xs;xs.reserve(10);
    for(size_t j=1;j<levels.size();++j) {
        const float a=levels[j-1],b=levels[j];
        xs.clear();
        auto last=*(pts.end()-1);
        for(auto p:pts) {
            if(std::min(p.y,last.y)<=a && std::max(p.y,last.y)>=b) {
                const float t=(p.x-last.x)/(p.y-last.y);
                xs.emplace_back(last.x+(a-last.y)*t,last.x+(b-last.y)*t);
            }
            last=p;
        }
        std::sort(xs.begin(),xs.end(),[](const std::pair<float,float>& p,const std::pair<float,float>& q){
            return p.first+p.second<q.first+q.second;
        });
        auto tint=[&](float y){return mix(land,0xf8cf82,std::max(0.f,1-std::abs(307-y)/209)*.44f);};
        for(size_t k=1;k<xs.size();k+=2)
            d.quad({xs[k-1].first,a},{xs[k].first,a},{xs[k].second,b},{xs[k-1].second,b},tint(a),tint(b));
    }
    edges(0,0xedefb5,1.9f);
}
void land(Drawing& d) {
    coast(d,{{72,132},{90,111},{125,115},{154,100},{203,114},{235,109},{264,119},{297,111},{308,132},
        {280,152},{305,165},{332,157},{343,124},{368,125},{401,144},{404,173},{424,189},{384,185},
        {366,199},{346,211},{322,230},{316,251},{322,269},{309,259},{296,241},{266,244},{257,257},
        {272,269},{290,261},{287,276},{302,293},{326,300},{320,313},{304,301},{280,293},{257,277},
        {233,266},{211,242},{193,214},{179,183},{155,154},{147,134},{105,144},{71,163},{95,137}},0x86b789);
    coast(d,{{313,309},{336,291},{367,297},{387,300},{402,316},{423,323},{453,349},{488,359},
        {475,383},{463,413},{441,430},{432,450},{406,466},{397,493},{378,521},{379,541},{366,538},
        {354,502},{357,461},{353,410},{328,392},{310,367},{306,343}},0x62af87);
    coast(d,{{365,90},{415,77},{458,83},{492,79},{517,95},{489,121},{472,123},{449,149},{431,155},
        {413,131},{399,109},{382,106}},0x9fcbb2);
    coast(d,{{571,214},{601,218},{601,201},{615,180},{640,172},{649,176},{658,160},{641,150},
        {624,160},{619,143},{653,111},{676,109},{684,127},{676,148},{703,142},{703,130},
        {742,123},{751,104},{786,116},{816,106},{846,110},{854,88},{885,85},{922,102},{964,99},
        {985,110},{1018,103},{1049,107},{1081,128},{1102,115},{1151,121},{1184,143},{1151,143},
        {1125,166},{1111,184},{1092,181},{1107,153},{1070,163},{1055,190},{1071,206},{1041,215},
        {1024,202},{1023,220},{1007,226},{1017,245},{1008,264},{986,278},{978,296},{992,311},
        {973,325},{957,309},{945,299},{941,325},{953,343},{944,350},{921,315},{906,283},
        {883,309},{862,339},{851,316},{835,286},{807,269},{795,262},{780,269},{810,283},
        {781,306},{753,317},{734,276},{712,244},{688,244},{680,230},{695,214},{670,213},
        {649,197},{643,203},{653,225},{641,219},{626,204},{598,215},{590,233},{570,234}},0x7cb496);
    coast(d,{{567,253},{598,239},{631,237},{655,249},{680,248},{710,252},{724,279},{736,301},
        {752,317},{775,313},{759,332},{734,350},{738,372},{724,393},{701,401},{701,420},{689,442},
        {660,455},{648,450},{638,420},{631,399},{626,384},{630,369},{616,346},{594,344},{564,341},
        {544,326},{530,302},{543,278},{559,271}},0xb6b377);
    coast(d,{{1004,430},{1035,419},{1048,402},{1073,400},{1090,411},{1101,396},{1122,411},
        {1131,439},{1141,455},{1121,485},{1090,483},{1076,463},{1061,454},{1031,468},{1006,472},
        {994,450}},0xa1b785);
    coast(d,{{293,96},{309,80},{344,91},{364,113},{329,110}},0x9fcbb2);
    coast(d,{{217,94},{238,79},{263,86},{260,100}},0xb6c7ab);
    coast(d,{{524,136},{538,128},{550,137},{535,143}},0xb6ccb1);
    coast(d,{{582,179},{592,158},{600,175},{610,184},{588,190}},0x87bf9b);
    coast(d,{{571,174},{581,173},{579,189},{570,189}},0x89bf91);
    coast(d,{{747,387},{763,371},{754,406},{745,417}},0x71ad80);
    coast(d,{{1064,233},{1073,212},{1080,224},{1065,246},{1041,251}},0x9abe8b);
    coast(d,{{1009,280},{1016,266},{1020,282}},0x9abe8b);
    coast(d,{{1017,295},{1034,313},{1030,332},{1019,318}},0x75ac76);
    coast(d,{{941,344},{960,354},{974,376},{957,372}},0x75a67b);
    coast(d,{{978,341},{1004,331},{1002,360},{984,366}},0x6da479);
    coast(d,{{973,380},{1004,380},{1034,393},{1005,390}},0x91ae7b);
    coast(d,{{1061,351},{1093,358},{1118,373},{1089,373},{1070,367}},0x85b681);
    coast(d,{{1175,502},{1182,481},{1189,493},{1168,510},{1152,531},{1141,532}},0x99c690);
    coast(d,{{304,275},{324,275},{349,286},{320,282}},0x83b485);
    // Mountain ranges are intentionally few so the market names stay legible.
    Pattern rng(501);
    auto ridge=[&](float x,float y,float dx,float dy,int n) {
        for(int j=0;j<n;++j) {
            float u=x+dx*j,v=y+dy*j+rng.range(-4,4),h=rng.range(8,16);
            d.shape({{u-8,v},{u,v-h},{u+11,v}},0x437f76);
            d.shape({{u-8,v},{u,v-h},{u+1,v}},0x70a784);
            d.shape({{u-3,v-h*.61f},{u,v-h},{u+4,v-h*.61f}},0xd4e6bf);
        }
    };
    ridge(183,151,6,9,9);ridge(333,336,4,11,6);ridge(362,411,1.9f,12,7);
    ridge(824,235,13,2,12);ridge(781,153,8,5,8);ridge(664,287,10,3,4);
    ridge(706,169,9,1,4);ridge(700,372,-4,9,5);
    auto woods=[&](float x,float y,float width,float height,int count) {
        for(int j=0;j<count;++j) {
            float a=rng.range(0,pi*2),k=std::sqrt(rng.next());
            float u=x+std::cos(a)*k*width,v=y+std::sin(a)*k*height;
            float h=rng.range(5,11);
            d.oval(u+2,v,5,1.8f,fade(0x295c4c,63),9);
            d.shape({{u-h*.44f,v},{u,v-h},{u+h*.52f,v}},fade(0x216057,174));
            d.shape({{u-h*.44f,v},{u,v-h},{u+.5f,v}},fade(0x78ae77,192));
        }
    };
    woods(242,149,31,18,25);woods(361,148,15,9,7);
    woods(391,348,41,21,44);woods(681,354,21,13,17);
    woods(982,150,76,19,63);woods(886,132,36,14,17);
    woods(1040,448,18,9,8);
    // Pale lakes and dune crests add detail at high zoom.
    for(auto p:{Point{264,164},Point{275,174},Point{270,177},Point{878,184}}) {
        d.oval(p.x,p.y,6,3,0x428d94,14);
        d.oval(p.x-1,p.y,4,1.8f,0x74bab1,12);
    }
    for(auto p:{Point{569,303},Point{590,278},Point{642,266},Point{682,270},Point{810,258},Point{1056,426}}) {
        for(int j=0;j<3;++j) {
            float u=p.x+j*7,v=p.y-j*4;
            d.shape({{u-8,v},{u,v-6},{u+10,v}},0xd6af65);
            d.shape({{u-8,v},{u,v-6},{u+1,v}},0xffdf96);
        }
    }
}
} // namespace

void world(Drawing& d,const MapView& m,float time) {
    d.background(0x17384c,0x1d6572);
    d.glow(618,306,586,414,fade(0x388c8f,158),fade(0x449296,0));
    const Rect view=d.extent;
    for(float x=std::floor(view.x/64)*64;x<view.x+view.w;x+=64) d.box(x,view.y,1,view.h,fade(0xb1e3d4,21));
    for(float y=std::floor(view.y/52)*52;y<view.y+view.h;y+=52) d.box(view.x,y,view.w,1,fade(0xb1e3d4,21));
    for(float x=std::floor(view.x/14)*14;x<view.x+view.w;x+=14) d.box(x,322,6,1.4f,fade(0xffedc3,66));
    Pattern swell(126);
    for(int j=0;j<106;++j) {
        const float u=swell.range(12,1268)+std::sin(j+time*.31f)*3,v=swell.range(12,608);
        for(int n=0;n<3;++n) d.arc(u+6*n,v,3,1.7f,0,pi,1,fade(0xb0ede6,58),5);
    }
    land(d);
    const auto& ports=markets();
    for(int j=1;j<int(ports.size());++j) {
        const auto& a=ports.front();const auto& b=ports[j];
        const float dx=b.x-a.x,dy=b.y-a.y;
        const float bend=std::min(162.f,std::abs(dx)*.22f+std::abs(dy)*.12f);
        auto at=[&](float t){return Point{a.x+t*dx,a.y+t*dy-4*t*(1-t)*bend};};
        const bool on=j==(m.highlight<0?m.region:m.highlight);
        int parts=std::max(20,int(std::hypot(dx,dy)*.11f));
        for(int n=0;n<parts;n+=on?1:2) {
            Point p=at(float(n)/parts),q=at(float(n+1)/parts);
            d.stroke(p.x,p.y,q.x,q.y,on?2.4f:1.55f,fade(on?0xffd576:0xfff4c9,on?246:155));
        }
        Point q=at(std::fmod(.14f*j+.032f*time,1.f));
        d.oval(q.x,q.y,4,4,0xfef2c4,12);
        d.glow(q.x,q.y,12,12,fade(0xffb243,192),fade(0xffb243,0),16);
    }
    // Compass rose.
    float x=113,y=468;
    d.arc(x,y,46,46,0,pi*2,1,fade(0xffdb9e,131),52);
    for(int j=0;j<48;++j) {
        float a=j*pi/24,u=std::cos(a),v=std::sin(a),k=j%3?49.f:53.f;
        d.stroke(x+u*46,y+v*46,x+u*k,y+v*k,1,fade(0xffdb9e,j%3?92:169));
    }
    for(int j=0;j<8;++j) {
        float a=j*pi/4,u=std::cos(a),v=std::sin(a),h=j%2?26.f:52.f;
        d.shape({{x,y},{x+u*h,y+v*h},{x+u*9-v*7,y+v*9+u*7}},j==6?0xffbc4b:0x90c8bd);
        d.shape({{x,y},{x+u*h,y+v*h},{x+u*9+v*7,y+v*9-u*7}},j==6?0xffedba:0x427f89);
    }
    d.oval(x,y,4,4,0xffd98d);
}
} // namespace iso
} // namespace gui
