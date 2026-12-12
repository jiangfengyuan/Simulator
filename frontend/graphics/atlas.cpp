#include "model.hpp"
#include "../coastlines.hpp"

namespace gui { namespace gfx {
void Builder::atlas() {
    // Unproject chart coordinates onto the same oblique camera as the campus.
    // Extruding below z=0 keeps port and label positions invariant.
    auto unproject=[](float x,float y,float z) {
        float s=(y-310)*.5f/iso::slope,d=(x-640)*.5f;
        return V3{s+d,s-d,z};
    };
    box(0,0,-9,4200,4200,0,{0x143d52,OceanChart});
    const Palette warm{0xd9aa58,Steel},skin{0xf0d9ad,Paper},ink{0x244552,Slate};
    // Thin brass compass and a set of points, laid flat into the atlas.
    const float cx=155,cy=421;
    auto dial=[&](float theta,float r,float z) {
        return unproject(cx+r*std::sin(theta),cy-r*std::cos(theta),z);
    };
    for(int j=0;j<64;++j) {
        float a=j*pi/32;
        tube(dial(a,53,-8.32f),dial(a+pi/32,53,-8.32f),.73f,warm,4);
        tube(dial(a,48,-8.35f),dial(a,j%4?51.f:55.f,-8.35f),j%4?.48f:.85f,skin,4);
    }
    for(int j=0;j<8;++j) {
        float a=j*pi/4;
        const auto tip=dial(a,j%2?31.f:j?57.f:64.f,-7);
        const auto middle=dial(0,0,-3);
        for(int side:{-1,1}) {
            auto edge=dial(a+side*pi/8,13,-7);
            // A kite split along its ridge, in alternating brass and ivory.
            auto shoulder=tip*.37f+edge*.63f;
            if(side<0) face(middle,edge,shoulder,tip,j==0?Palette{0xc95232,Trim}:warm);
            else face(middle,tip,shoulder,edge,skin);
        }
    }
    tube(dial(0,0,-3.5f),dial(0,0,-2),3.9f,ink,12);
    // Two small survey vessels give scale to the chart.
    auto boat=[&](float x,float y,float phi) {
        Group vessel(pose,unproject(x,y,-8.98f),phi);
        box(0,0,0,27,7,3,ink);
        box(0,0,3,25,6,1.1f,skin);
        tube({-3,0,4},{-3,0,21},.6f,warm,5);
        face({-3,-.5f,18},{-3,-.5f,6},{10,-.5f,6},{6,-.5f,10},skin);
        face({-5,0,16},{-11,0,9},{-13,0,6},{-5,0,6},warm);
        for(int sign:{-1,1}) tube({-12,sign*3.f,.32f},{-27,sign*7.f,.38f},.42f,skin,4,.21f);
    };
    boat(521,334,.31f);boat(1178,303,pi+.31f);
    boat(766,461,-.32f);

    coastlines([&](Coast points,unsigned hue) {
        std::vector<float> bands;
        auto prev=*(points.end()-1);
        for(auto pt:points) {
            bands.push_back(pt.y);
            if(detail && (pt.x!=prev.x || pt.y!=prev.y))
                tube(unproject(prev.x,prev.y,.1f),unproject(pt.x,pt.y,.1f),.68f,warm,4);
            face(unproject(prev.x,prev.y,-9),unproject(pt.x,pt.y,-9),
                 unproject(pt.x,pt.y,0),unproject(prev.x,prev.y,0),{0xae8856,Stone});
            prev=pt;
        }
        std::sort(bands.begin(),bands.end());
        for(size_t i=1;i<bands.size();++i) {
            const float y0=bands[i-1],y1=bands[i];
            if(y0==y1) continue;
            std::vector<std::pair<float,float>> edges;
            for(auto pt:points) {
                if(std::min(prev.y,pt.y)<=y0 && std::max(prev.y,pt.y)>=y1) {
                    auto interp=[&](float y){return prev.x+(pt.x-prev.x)*(y-prev.y)/(pt.y-prev.y);};
                    edges.emplace_back(interp(y0),interp(y1));
                }
                prev=pt;
            }
            std::sort(edges.begin(),edges.end(),[](auto a,auto b){return a.first+a.second<b.first+b.second;});
            for(size_t j=1;j<edges.size();j+=2) {
                const auto a=edges[j-1],b=edges[j];
                const V3 v[]={unproject(a.first,y0,0),unproject(b.first,y0,0),
                              unproject(b.second,y1,0),unproject(a.second,y1,0)};
                const uint k=uint(mesh.vertices.size());
                for(auto p:v) mesh.vertices.push_back({p,{0,0,1},hue|(LandChart<<24),0});
                mesh.indices.insert(mesh.indices.end(),{k,k+1,k+2,k,k+2,k+3});
            }
        }
    });
    auto ridge=[&](float x,float y,float dx,float dy,int n){
        for(int i=0;i<n;++i) {
            auto p=unproject(x+dx*i+vary(-4,4),y+dy*i+vary(-5,5),0);
            float h=vary(9,21),r=vary(7,14);
            const V3 top=p+V3{vary(-6,6),vary(-6,6),h};
            tube(p,top,r,{0x685639,Stone},5,.028f);
            tube(p*.31f+top*.69f,top+V3{0,0,.3f},r*.37f,{0xf9ead3,Stone},5,.055f);
            if(detail) for(int side:{-1,1}) {
                const auto q=p+V3{side*8.f,vary(-9,9),0};
                tube(q,q+V3{0,0,h*.54f},r*.58f,{0x807556,Stone},5,.05f);
            }
        }
    };
    ridge(183,151,6,9,9);ridge(333,336,4,11,6);ridge(362,411,1.9f,12,7);
    ridge(824,235,13,2,12);ridge(781,153,8,5,8);ridge(664,287,10,3,4);
    ridge(706,169,9,1,4);ridge(700,372,-4,9,5);
    auto forest=[&](float x,float y,int count) {
        for(int i=0;i<count;++i) {
            auto p=unproject(x+vary(-27,27),y+vary(-14,14),0);
            tube(p,p+V3{0,0,vary(5,12)},vary(2.2f,4.7f),{choose({0x195047,0x304e3b,0x537044}),Leaves},5,.08f);
        }
    };
    if(detail) {
        forest(243,157,22);forest(383,359,22);forest(628,324,19);
        forest(930,138,29);forest(1056,130,12);forest(884,198,11);
        forest(1107,446,10);forest(818,181,9);
    }
    for(int i=0;i<8;++i) {
        auto& market=markets()[i];
        auto p=unproject(market.x,market.y,0);
        tag=i+1;
        tube(p+V3{0,0,-9},p+V3{0,0,2},16,{0xe4b14e,Steel},16);
        for(int j=0;j<5;++j)
            box(p.x+6*std::cos(j*1.26f),p.y+6*std::sin(j*1.26f),2,5,5,vary(6,16),{0xe3ded1,Stone});
    }
    tag=0;
    for(auto edge:{std::make_pair(0,1),{1,2},{0,3},{3,4},{4,5},{3,6},{3,7},{7,1}}) {
        auto a=markets()[edge.first],b=markets()[edge.second];
        tag=uint(edge.first+1)<<24|uint(edge.second+1)<<28;
        for(int k=0;k<24;++k) {
            auto line=[&](float u) {
                return unproject(a.x+(b.x-a.x)*u,a.y+(b.y-a.y)*u,5+31*std::sin(u*pi));
            };
            tube(line(k/24.f),line((k+.78f)/24.f),1.08f,{0xf7b95e,TradeRoute},5);
        }
    }
    tag=0;
}
}} // namespace gui::gfx
