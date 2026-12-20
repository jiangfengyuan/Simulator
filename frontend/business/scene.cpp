#include "desk.hpp"

#include <algorithm>

namespace gui {
using namespace theme;
using std::string;
using std::to_string;

void WorldDesk::scene(Rect area,Place place,Facility facility,Room target) {
    MapView map;
    map.where=place;map.building=facility;map.room=target;
    const auto date=playing()?world::date(w().now):world::date(world::at(opening().year));
    const auto& city=world::city(playing()?u().city:opening().city);
    map.localHour=playing()?date.hour+date.minute/60.f:opening().hour;
    map.era=date.year<1950?MapView::Prewar:date.year<1970?MapView::Postwar:
            date.year<2000?MapView::Industrial:MapView::Modern;
    // The palette and block layout never consume the simulation's random state.
    map.region=(city.id+city.continent*3)%8;
    if(place==Place::City) {
        if(city.id==3) map.cityStyle=MapView::Arcades;
        if(city.id==2 && map.era==MapView::Industrial) map.cityStyle=MapView::MillYard;
        if(city.id==5 && map.era==MapView::Prewar) map.cityStyle=MapView::LakeTown;
    }
    if(playing()) {
        const auto& data=w();
        const auto& company=u();
        map.sites=int(data.sites.size());
        map.inventory=company.stock;
        map.pendingManager=company.authorized && !data.attention.empty();
        map.danger=data.bankrupt || world::availableCapital(data)<world::dailyCost(data)*7;
        for(const auto& j:data.jobs) if(j.site==selected) {
            ++map.contractCount;
            if(j.stage==world::Stage::Accepted || j.stage==world::Stage::Ready) map.signedOrder=true;
        }
        map.workshop=world::stockBased(company.kind)?Workshop::Stock:company.equipment>1?Workshop::Equipment:Workshop::Hours;
        const int n=int(data.days.size());
        const int first=std::max(0,n-5);
        Amount high=std::max<Amount>(1,data.book.cash());
        for(int i=first;i<n;++i) high=std::max(high,data.days[i].cash);
        for(int i=first;i<n;++i) map.balance[map.balanceCount++]=int(world::ratio(data.days[i].cash,100,high));
        map.balance[map.balanceCount++]=int(world::ratio(data.book.cash(),100,high));
    }
    const bool interactive=screen==Studio;
    const float mid=area.x+area.w/2,center=area.y+area.h/2;
    if(interactive && (studioCamera.subject!=int(place) || !SDL_RectsEqualFloat(&studioCamera.bounds,&area))) {
        studioCamera={};studioCamera.bounds=area;studioCamera.subject=int(place);
    }
    // Centre each opening on its trading street, mill, docks or lake pier.
    static const struct {float scale,x,y;} frames[OpeningCount]={
        {1.5f,.18f,.10f},{1.5f,-.18f,.14f},{1.32f,.18f,-.33f},{1.42f,.29f,-.37f}
    };
    const auto framing=frames[featured];
    if(!interactive && displayedStory!=featured) {
        if(displayedStory!=-1) {
            storyReveal.reset();
            a.animate(storyReveal,0);
        }
        displayedStory=featured;
    }
    // Settle into the new composition without sliding text or hit targets.
    // A new selection interrupts the shot immediately.
    const float focus=interactive?1.f:1.f+.035f*(1.f-a.animate(storyReveal,1,480));
    const float width=interactive?std::min(area.w,area.h*2.18f)*studioCamera.scale:
        std::max(area.w,area.h*1.78f)*framing.scale*focus;
    const float height=interactive?std::min(area.h,area.w*.605f)*studioCamera.scale:
        std::max(area.h,area.w*.51f)*framing.scale*focus;
    const Rect view{mid-width*.5f+(interactive?studioCamera.dx:framing.x*width),
                    center-height*.5f+(interactive?studioCamera.dy:framing.y*height),width,height};
    r().clip(area);
    r().gradient(area.x,area.y,area.w,area.h,rgb(49,89,85),Navy);
    const int pinCount=interactive?placeCount(place):0;
    Point positions[6]{},pins[6]{};
    string labels[6];
    Screen pages[6]{};
    const float pw=std::min(152.f,area.w*.19f),ph=36.f;
    for(int i=0;i<pinCount;++i) {
        const auto p=location(map,i);
        const float px=view.x+p.x*width/1280,py=view.y+p.y*height/620;
        positions[i]={px,py};
        if(studioCamera.scale>1 && !SDL_PointInRectFloat(&positions[i],&area)) continue;
        float dx=px<mid?-pw*.67f:pw*.67f;
        float dy=py<center?-60.f:49.f;
        if(place==Place::Building) {dx=0;dy=i?56.f:-65.f;}
        if(place==Place::Department) {dx=px<mid?-pw*.77f:pw*.77f;dy=-54;}
        if(place==Place::City) {
            static const Screen list[]={Studio,Cities,Finance,Offers,Group,People};
            labels[i]=siteName(Site(i));pages[i]=list[i];
        } else if(place==Place::Campus) labels[i]=buildingName(Facility(i));
        else if(place==Place::Building) labels[i]=roomName(Room(int(facility)*3+i),map.workshop);
        else {
            static const Screen work[][2]={
                {Today,Finance},{People,Jobs},{Group,Cities},{Offers,Jobs},{Jobs,Cities},{Offers,Cities},
                {Jobs,People},{Offers,Group},{Jobs,People},{Finance,Group},{Jobs,Finance},{Finance,Group}};
            static const char* names[]={"今日经营","客户报价","业务交付","员工授权","财务报表","企业集团","城市市场"};
            pages[i]=work[int(target)][i];labels[i]=names[pages[i]-Today];
        }
        auto& pin=pins[i];
        pin.x=std::max(area.x+8,std::min(area.x+area.w-pw-8,px+dx-pw/2));
        pin.y=std::max(area.y+12,std::min(area.y+area.h-ph-10,py+dy-ph/2));
        for(int n=0;n<i;++n) if(!labels[n].empty() && std::abs(pins[n].x-pin.x)<pw+6 && std::abs(pins[n].y-pin.y)<ph+6)
            pin.y=pins[n].y>center?pins[n].y-ph-8:pins[n].y+ph+8;
        pin.y=std::max(area.y+12,std::min(pin.y,area.y+area.h-ph-10));
        const SDL_FPoint mouse{a.mouseX_,a.mouseY_};
        const Rect rect{pin.x,pin.y,pw,ph};
        if(SDL_PointInRectFloat(&mouse,&rect)) map.highlight=i;
    }
    r().landscape(view,area,map,a.clock());
    for(int i=0;i<pinCount;++i) {
        if(labels[i].empty()) continue;
        const auto& p=pins[i];
        r().line(positions[i].x,positions[i].y,p.x+pw/2,p.y+ph/2,Honey,2);
        r().dot(positions[i].x,positions[i].y,5,Gold);r().dot(positions[i].x,positions[i].y,2,Teal);
        const auto page=pages[i];
        button(labels[i],p.x,p.y,pw,ph,[this,i,page]{
            if(where==Place::Campus) {building=Facility(i);where=Place::Building;}
            else if(where==Place::Building) {room=Room(int(building)*3+i);where=Place::Department;}
            else if(page==Studio) where=Place::Campus;
            else open(page);
        },map.highlight==i?Style::Gold:Style::Glass,Icon::Pin);
    }
    r().clearClip();
}
void WorldDesk::studio() {
    const float x=a.margin(),b=a.W()-2*x,h=a.H()-220;
    const float width=std::min(369.f,b*.3f),left=x+b-width;
    const auto& data=w();
    const auto& unit=u();
    const auto q=world::quote(data,selected);
    scene({x,136,b-width-14,h},where,building,room);
    a.panel(left,136,width,h);
    const float l=left+16,c=width-32;
    label(locationName(selected),l,166,c,18,Pine,true);
    label(world::productName(unit),l,201,c,15,Muted);
    r().rectangle(l,222,c,1,Line);
    a.valueLine("团队",to_string(unit.staff)+" 人",l,249,c);
    a.valueLine("使用工位",to_string(q.used)+" / "+to_string(q.capacity),l,281,c);
    if(world::stockBased(unit.kind)) a.valueLine("现有库存",to_string(unit.stock)+" "+q.unit,l,313,c);
    else if(q.clientLimit) a.valueLine("服务容量",to_string(q.clients)+" / "+to_string(q.clientLimit),l,313,c);
    else a.valueLine("剩余需求",to_string(q.available)+" "+q.unit,l,313,c);
    a.valueLine("现金",money(data.book.cash()),l,345,c,Teal,true);
    a.valueLine("累计交付",to_string(unit.delivered)+" 笔",l,377,c);
    label(world::message(data),l,136+h-127,c,14,Brass);
    button(staffRunning()?"员工经营至日结":world::nextStep(data,selected),l,136+h-93,c,49,[this]{recommend();},Style::Gold,Icon::Arrow);
    const float y=a.H()-65;
    button("城市",x,y,109,43,[this]{where=Place::City;},where==Place::City?Style::Selected:Style::Plain,Icon::Buildings);
    button("园区",x+119,y,109,43,[this]{where=Place::Campus;},where==Place::Campus?Style::Selected:Style::Plain,Icon::Home);
    if(where==Place::Building || where==Place::Department) button(buildingName(building),x+238,y,139,43,[this]{where=Place::Building;},
       where==Place::Building?Style::Selected:Style::Plain);
#ifdef __APPLE__
    label("捏合缩放，双指平移，0 复位，Esc 返回上层。",x+397,y+22,b-412,14,Muted,false,Align::Right);
#else
    label("选择建筑、房间和工位进入对应业务。Esc 返回上层。",x+397,y+22,b-412,14,Muted,false,Align::Right);
#endif
}
} // namespace gui
