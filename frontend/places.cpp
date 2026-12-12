#include "isometric.hpp"

namespace gui {
const char* buildingName(Facility id) {
    static const char* names[]={"总部大楼","交易中心","运营中心","财务楼"};
    return names[int(id)];
}
const char* roomName(Room room,Workshop type) {
    if(room==Room::Production)
        return type==Workshop::Equipment?"制造车间":type==Workshop::Hours?"项目组":"备货车间";
    if(room==Room::Warehouse && type==Workshop::Hours) return "资源调度室";
    if(room==Room::Quality && type==Workshop::Hours) return "项目验收室";
    static const char* names[]={"总经理室","经理办公室","董事会议室","销售部","履约部","展厅",
        "生产部","仓储部","质检部","资金部","结算部","档案室"};
    return names[int(room)];
}
const char* siteName(Site site) {
    static const char* names[]={"企业园区","货运港","金融区","交易区","市政厅","科技园"};
    return names[int(site)];
}
int placeCount(Place where) {
    switch(where) {
        case Place::World:return int(markets().size());
        case Place::City:return 6;
        case Place::Campus:return 4;
        case Place::Building:return 3;
        case Place::Department:return 2;
        case Place::Desk:return 0;
    }
    return 0;
}

Landmark location(const MapView& map,int index) {
    if(index<0 || index>=placeCount(map.where)) return {};
    auto prism=[](Point pin,float k,float span,float height,float elevation) {
        const float width=span*k;
        const float depth=width*iso::slope;
        return Landmark{pin.x,pin.y,width,depth+height*k,depth/2,elevation*k};
    };
    if(map.where==Place::World) {
        const auto& port=markets()[index];
        return {port.x,port.y,50,45};
    }
    if(map.where==Place::City) {
        const auto& pt=iso::cityCenters[index];
        auto c=iso::cityCamera.p(pt.x,pt.y,16);
        const float roofs[]={139,82,175,63,102,101};
        return prism(c,iso::cityCamera.k,328,roofs[index],16);
    }
    if(map.where==Place::Campus) {
        const auto& t=iso::campusLots[index];
        auto c=iso::Viewport{}.p(t.u+t.w/2,t.v+t.h/2,8);
        const float roofs[]={141.f+17*std::min(2,(map.sites-1)/2),72,78,102};
        return prism(c,1,t.w+t.h,roofs[index],8);
    }
    if(map.where==Place::Building) {
        auto c=iso::floorCamera.p(index==2?106.f:-106.f,index==1?106.f:-106.f,7);
        return prism(c,iso::floorCamera.k,376,70,7);
    }
    // Anchors identify interactive furniture in department coordinates.
    static const Point points[][2]={
        {{-2,5},{45,-39}},{{23,-44},{-25,6}},{{10,3},{-12,-54}},
        {{-27,13},{27,-38}},{{-29,-19},{43,33}},{{-34,0},{39,-3}},
        {{-24,-15},{34,24}},{{-32,-38},{35,14}},{{-12,23},{41,-17}},
        {{-30,-40},{36,0}},{{-31,23},{21,-32}},{{-38,-14},{0,31}}
    };
    const Point pos=points[int(map.room)][index];
    auto c=iso::roomCamera.p(pos.x*1.28f,pos.y*1.28f,20);
    return {c.x,c.y,137,102};
}

void Renderer::landscape(Rect a,Rect viewport,const MapView& map,float time) {
    Rect canvas=viewport;
    canvas.y+=offsetY_;
    drawing::ScenePass pass(renderer_,sceneBuffer_,canvas,density_);
    const float sx=canvas.w/viewport.w,sy=canvas.h/viewport.h;
    const Rect projected{canvas.x+(a.x-viewport.x)*sx,canvas.y+(a.y-viewport.y)*sy,a.w*sx,a.h*sy};
    drawing::Drawing d(renderer_,projected,1280,620,map.where==Place::City?82000:42000,canvas);
    switch(map.where) {
        case Place::World:iso::world(d,map,time);break;
        case Place::City:iso::city(d,map,time);break;
        case Place::Campus:iso::campus(d,map,time);break;
        case Place::Building:iso::floor(d,map,time);break;
        case Place::Department:iso::room(d,map,time);break;
        case Place::Desk:break;
    }
}
} // namespace gui
