#include "app.hpp"
#include <algorithm>
#include <cmath>

namespace gui {
using namespace theme;
using std::to_string;
namespace {
struct Destination { const char* name; Icon icon; };
Destination target(const MapView& m,int index) {
    if(m.where==Place::World) return {markets()[index].city,index?Icon::Pin:Icon::Sail};
    if(m.where==Place::City) {
        const Icon icons[]={Icon::Buildings,Icon::Box,Icon::Bank,Icon::Briefcase,Icon::Flag,Icon::Globe};
        if(!index && m.region>0) return {"地区商会",Icon::Buildings};
        return {siteName(Site(index)),icons[index]};
    }
    if(m.where==Place::Campus) {
        const Icon icons[]={Icon::Buildings,Icon::Briefcase,Icon::Box,Icon::Bank};
        return {buildingName(Facility(index)),icons[index]};
    }
    if(m.where==Place::Building) {
        const auto id=Room(3*int(m.building)+index);
        const Icon icons[]={Icon::Desk,Icon::People,Icon::Buildings,Icon::Folder,Icon::Box,Icon::Globe,
                            Icon::Gear,Icon::Box,Icon::Check,Icon::Wallet,Icon::Bills,Icon::Archive};
        return {roomName(id,m.workshop),icons[int(id)]};
    }
    const Destination links[][2]={
        {{"坐到办公桌前",Icon::Desk},{"经营终端",Icon::Screen}},
        {{"经理授权",Icon::People},{"决策日志",Icon::Book}},
        {{"扩张与投资",Icon::Buildings},{"组织与资金池",Icon::Link}},
        {{"洽谈新订单",Icon::Folder},{"已签合同",Icon::Check}},
        {{"履约合同",Icon::Box},{"尾款与周报",Icon::Report}},
        {{"世界市场",Icon::Globe},{"业务扩张",Icon::Buildings}},
        {{"资源采购",Icon::Box},{"订单排期",Icon::Calendar}},
        {{"补充资源",Icon::Box},{"供应商账单",Icon::Bills}},
        {{"合同交付",Icon::Check},{"本周报告",Icon::Report}},
        {{"筹资与预算",Icon::Wallet},{"资金流水",Icon::Book}},
        {{"应收与应付",Icon::Bills},{"结算周报",Icon::Report}},
        {{"历史周报",Icon::Archive},{"资金流水",Icon::Book}}
    };
    return links[int(m.room)][index];
}
std::string activity(const MapView& m) {
    if(m.highlight>=0) {
        if(m.where==Place::Campus) {
            std::string hint;
            for(int j=0;j<3;++j) {
                if(j) hint+="   ·   ";
                hint+=roomName(Room(m.highlight*3+j),m.workshop);
            }
            return hint;
        }
        if(m.where==Place::Building) {
            MapView room=m;
            room.where=Place::Department;
            room.room=Room(int(m.building)*3+m.highlight);
            return std::string(target(room,0).name)+"   /   "+target(room,1).name;
        }
        if(m.where==Place::City) {
            const char* actions[]={"进入企业园区","办理资源采购","查看资金与预算","洽谈客户订单","查看挑战进度","考察当地行业"};
            if(m.region && !m.highlight) return "比较当地行业的扩张方案";
            return actions[m.highlight];
        }
    }
    if(m.where==Place::City) return "选择城区，办理经营事项";
    if(m.where==Place::Building) return "选择房间，进入部门";
    if(m.where==Place::Department) return "选择工作台，办理业务";
    return "选择建筑，进入楼层";
}
} // namespace

bool App::onMap() const {
    return !home_ && game_->loaded() && game_->page==Page::Dashboard && game_->view==View::Office &&
           map_.where!=Place::Desk && dialog_==Dialog::None && input_==Input::None && !game_->pending();
}
void App::centerMap() {
    panX_=panY_=0;zoom_=1;
    panning_=dragged_=false;
    pressedName_.clear();
}
void App::place(Place where,bool keepParent) {
    // Direct jumps start a new route. Entering a location keeps the parent's
    // framing, in proportions so a resize while indoors still restores it.
    if(keepParent) parents_.push_back({map_.where,zoom_,panX_/mapWidth(),panY_/(bottom()-top())});
    else parents_.clear();
    map_.where=where;
    if(where!=Place::City && where!=Place::World) map_.region=0;
    if(where==Place::Desk) {
        map_.building=Facility::Headquarters;map_.room=Room::Director;
    }
    centerMap();
    arrived_=SDL_GetTicks();
    setView(View::Office);
}
void App::leavePlace() {
    if(!parents_.empty()) {
        const auto parent=parents_.back();
        parents_.pop_back();
        map_.where=parent.where;
        centerMap();zoom_=parent.zoom;
        shiftMap(parent.panX*mapWidth(),parent.panY*(bottom()-top()));
        arrived_=SDL_GetTicks();
        setView(View::Office);
        return;
    }
    switch(map_.where) {
    case Place::World:place(Place::Campus);break;
    case Place::City:place(Place::World);break;
    case Place::Campus:showDialog(Dialog::Pause);break;
    case Place::Building:place(Place::Campus);break;
    case Place::Department:place(Place::Building);break;
    case Place::Desk:place(Place::Department);break;
    }
}

void App::visit(int index) {
    if(index<0 || index>=placeCount(map_.where) || !onMap()) return;
    if(map_.where==Place::World) {
        map_.region=index;place(Place::City,true);return;
    }
    if(map_.where==Place::City) {
        switch(Site(index)) {
            case Site::Campus:
                if(!map_.region) place(Place::Campus,true);
                else showDialog(Dialog::Market);
                break;
            case Site::Exchange:navigate(Page::Orders);break;
            case Site::Port:navigate(Page::Orders,2);break;
            case Site::Bank:navigate(Page::Finance);break;
            case Site::Innovation:showDialog(Dialog::Market);break;
            case Site::CityHall:navigate(Page::Reports,1);break;
        }
        return;
    }
    if(map_.where==Place::Campus) {
        map_.building=Facility(index);
        place(Place::Building,true);return;
    }
    if(map_.where==Place::Building) {
        map_.room=Room(3*int(map_.building)+index);
        place(Place::Department,true);return;
    }
    switch(map_.room) {
        case Room::Director:
            if(index==0) place(Place::Desk,true);
            else setView(View::Terminal);
            break;
        case Room::Management:navigate(Page::Manager,index);break;
        case Room::Board:navigate(Page::Group,index);break;
        case Room::Sales:navigate(Page::Orders,index);break;
        case Room::Dispatch:case Room::Quality:
            if(index) navigate(Page::Reports);else navigate(Page::Orders,1);
            break;
        case Room::Showroom:
            if(index) navigate(Page::Group);else place(Place::World);
            break;
        case Room::Production:navigate(Page::Orders,index?1:2);break;
        case Room::Warehouse:
            if(index) navigate(Page::Finance,1);else navigate(Page::Orders,2);
            break;
        case Room::Capital:navigate(Page::Finance,index?2:0);break;
        case Room::Billing:
            if(index) navigate(Page::Reports);else navigate(Page::Finance,1);
            break;
        case Room::Archives:navigate(index?Page::Finance:Page::Reports,2);break;
    }
}

void App::shiftMap(float dx,float dy) {
    const float maxX=(zoom_-1)*mapWidth()*.5f,maxY=(zoom_-1)*(bottom()-top())*.5f;
    panX_=std::max(-maxX,std::min(maxX,panX_+dx));
    panY_=std::max(-maxY,std::min(maxY,panY_+dy));
}
void App::zoom(float step,float x,float y) {
    const float next=std::max(1.f,std::min(3.35f,zoom_+step));
    const float mult=next/zoom_;
    panX_=(panX_+mapWidth()/2-x)*mult-mapWidth()/2+x;
    const float cy=(top()+bottom())*.5f;
    panY_=(panY_+cy-y)*mult-cy+y;
    zoom_=next;
    shiftMap(0,0);
}

void App::marketDialog() {
    const auto& market=markets()[map_.region];
    const auto a=modal(752,big()?671.f:597.f,std::string(market.city)+"   /   行业考察",Icon::Globe);
    auto& r=*renderer_;
    const float x=a.x+23,w=a.w-46,from=a.y+84,by=a.y+a.h-74;
    scrollArea(from,by-10,modalScroll_);
    r.label("选择行业查看自建、投资和收购报价。城市只用于导航，报价采用当前存档的市场条件。",
            x,from+row(19),w,14,Muted);
    float v=from+row(53);
    for(auto id:market.sectors) {
        const auto profile=sim::industryProfile(id);
        const std::string sector=id;
        r.round(x,v,w,row(108),10,Linen);
        r.sectorArt(sectorIndex(id),{x+9,v+row(10),171,row(88)},7);
        r.label(profile.name,x+200,v+row(30),w-387,17,Ink,Align::Left,true);
        r.label(resourceName(group::resourceType(id))+"型    /    "+profile.contract,x+200,v+row(57),w-387,13,Muted);
        int count=0;
        for(const auto& c:game_->state().companies) if(c.sector==sector) ++count;
        r.label(count?"集团已有 "+to_string(count)+" 项业务":"尚未进入该行业",x+200,v+row(83),w-387,13,count?Teal:Brass);
        button("比较报价",x+w-170,v+row(31),152,row(47),[this,sector]{groupSector_=sector;navigate(Page::Group);},
               Style::Primary,Icon::Arrow);
        v+=row(120);
    }
    finish(v+8);
    endArea(modalScroll_,maxModalScroll_);
    scrollbar(x+w+9,from,by-from-11,modalScroll_,maxModalScroll_);
    button("世界地图",x,by,175,45,[this]{place(Place::World);},Style::Plain,Icon::Globe);
    button("返回园区",x+w-180,by,180,45,[this]{place(Place::Campus);},Style::Dark,Icon::Buildings);
}

void App::spatialView() {
    auto& r=*renderer_;
    if(map_.where==Place::Desk) {
        office();
        button("企业园区",W()-354,top()+14,137,45,[this]{place(Place::Campus);},Style::Glass,Icon::Buildings);
        button("返回总经理室",W()-205,top()+14,187,45,[this]{leavePlace();},Style::Glass,Icon::Left);
        return;
    }
    const auto& s=game_->state();
    const auto* c=game_->company(game_->selectedCompany);
    const bool world=map_.where==Place::World,city=map_.where==Place::City;
    const bool park=map_.where==Place::Campus,building=map_.where==Place::Building;
    const bool room=map_.where==Place::Department;
    const auto type=group::resourceType(c->sector);
    map_.workshop=type==group::Resource::Stock?Workshop::Stock:type==group::Resource::Equipment?Workshop::Equipment:Workshop::Hours;
    map_.inventory=c->stock;
    map_.sites=1+int(std::count_if(s.holdings.begin(),s.holdings.end(),[](const group::Holding& h){return h.percent>50;}));
    map_.signedOrder=c->ordered;map_.owned=desk_.ownership>50;
    map_.danger=risk_.company!=0;
    map_.pendingManager=!desk_.proposals.empty()&&desk_.proposals.front().needsApproval&&!c->approved&&!c->dismissed;
    map_.contractCount=int(std::count_if(s.contracts.begin(),s.contracts.end(),[c](const group::Contract& x){return x.unit==c->id;}));
    const float viewW=mapWidth();
    const float height=bottom()-top(),centerY=top()+height/2;
    // Bound the unzoomed camera on both axes. Even a portrait or ultrawide
    // window must have a reachable pin for every destination at reset.
    const float targetW=std::min(viewW,height*2.20f);
    const float targetH=std::min(height,viewW*(world?.52f:.605f));
    const Uint64 elapsed=SDL_GetTicks()-arrived_;
    const float ease=game_->motion && !acceptance_ && game_->graphics.transition && elapsed<450?1.f-float(elapsed)/450.f:0;
    const float entry=1.f+.11f*ease*ease;
    const float artW=targetW*zoom_*entry,artH=targetH*zoom_*entry;
    const float left=(viewW-artW)/2+panX_,y0=centerY-artH/2+panY_;
    const float kx=artW/1280,ky=artH/620;
    const Rect viewport{0,top(),viewW,height};
    r.clip(viewport);
    r.gradient(0,top(),viewW,height,world?Deep:rgb(36,83,87),Navy);
    const int count=placeCount(map_.where);
    struct Pin {float x=0,y=0,w=0,h=0,cx=0,cy=0;bool active=false,important=false;};
    std::array<Pin,8> pins{};
    map_.highlight=-1;
    float ph=big()?38.f:32.f;
    for(int n=0;n<count;++n) {
        auto& pin=pins[n];
        const auto dest=target(map_,n);
        const auto loc=location(map_,n);
        const float cx=left+loc.x*kx,cy=y0+loc.y*ky;
        const float pw=std::min(viewW*.226f,std::max(100.f,float(r.measure(dest.name,14,0,true).width)+54));
        float px=cx,py=cy-ph-(world?17.f:23.f);
        if(room) {
            const auto other=location(map_,1-n);
            const bool leftSide=loc.x==other.x?n==0:loc.x<other.x;
            const float shift=std::min(viewW*.135f,175.f);
            px+=leftSide?-shift:shift;
            py=cy-ph-37;
        }
        if(park || city) {
            const float outer=(cx<viewW*.47f?-1.f:1.f);
            px=cx+outer*std::min(.135f*viewW,loc.width*kx*.6f);
            py=cy-ph-(park?65.f:38.f);
            if(park && n==3) py=cy+38;
        }
        if(building) py=n==0?cy-ph-67:cy+37;
        if(py<top()+66 && cy>top()+31) py=cy+18;
        if(cy<top()-10 || cy>bottom()+10 || cx<1 || cx>viewW-1) continue;
        px=std::max(pw/2+9,std::min(viewW-pw/2-9,px));
        py=std::max(top()+63,std::min(bottom()-ph-64,py));
        // Keep the label visually linked to the projected target, even when
        // the book is resized. Prefer the closest free vertical slot.
        for(int pass=0;pass<12;++pass) {
            float candidate=py+((pass+1)/2)*(pass%2?-1.f:1.f)*(ph+5);
            if(candidate<top()+61 || candidate+ph>bottom()-63) continue;
            bool free=true;
            for(int j=0;j<n;++j) if(pins[j].w && std::abs(pins[j].x-px)<(pins[j].w+pw)/2+4 &&
                std::abs(pins[j].y-candidate)<ph+4) free=false;
            if(free) {py=candidate;break;}
        }
        const float hw=std::max(43.f,loc.width*kx),hh=loc.height*ky;
        const float begin=loc.cap>0?cy+(loc.foot+loc.cap)*ky-hh:cy-hh*.66f;
        const Rect object{cx-hw/2,begin,hw,hh};
        const Rect label=game_->labels?Rect{px-pw/2,py,pw,ph}:Rect{cx-12,cy-12,24,24};
        const bool over=hot(dest.name,label,[this,n]{visit(n);},false,object,loc.cap*ky);
        pin={px,py,pw,ph,cx,cy,over,(park&&n==0)||(world&&n==map_.region)||(city&&n==0)||(building&&n==0&&map_.building==Facility::Headquarters)};
        if(over) map_.highlight=n;
    }
    r.landscape({left,y0,artW,artH},viewport,map_,clock());
    if(!surface_->native() && !world) {
        // Keep the same weather and clock controls on the low memory path.
        // All decoration stays below the pins and management book.
        const int weather=gfx::skyFor(game_->graphics.weather,s.week);
        const float hour=sunHour();
        const float light=std::min(1.f,std::max(0.f,std::min(hour-5,20-hour)/3));
        r.rectangle(0,top(),viewW,height,alpha(rgb(15,28,59),int((1-light)*161)));
        if(hour>16.5f && hour<20) r.gradient(0,top(),viewW,height,
            alpha(rgb(247,156,79),65),alpha(Honey,0));
        if(weather==2) r.gradient(0,top(),viewW,height,alpha(White,105),alpha(White,35));
        if(park || city) {
            if(gfx::seasonOf(s.week)==2) r.rectangle(0,top(),viewW,height,alpha(rgb(185,107,47),22));
            if(gfx::seasonOf(s.week)==3) r.rectangle(0,top(),viewW,height,alpha(White,30));
            if(weather==3 || weather==4) {
                const bool snow=weather==4;
                const float sec=clock();
                for(int i=0;i<186;++i) {
                    const float yy=std::fmod(i*317.4f+sec*(snow?42:375),height);
                    const float xx=std::fmod(i*451.8f+viewW-yy*.13f,viewW);
                    if(snow) r.dot(xx,top()+yy,1.72f,alpha(White,148));
                    else r.line(xx,top()+yy,xx-1.35f,top()+yy+9,alpha(White,76),1);
                }
            }
        }
    }
    r.gradient(0,top(),viewW,76,alpha(Night,103),alpha(Night,0));
    r.gradient(0,bottom()-93,viewW,93,alpha(Night,0),alpha(Night,103));
    // Labels and hit rectangles share the projected object, including after pan/zoom.
    for(int j=0;j<count;++j) {
        const auto& p=pins[j];if(!p.w) continue;
        const float x=p.x-p.w/2,y=p.y-(p.active&&game_->motion?3.f:0.f);
        const bool direction=p.y<p.cy;
        const auto dest=target(map_,j);
        const bool warn=park && ((j==3 && map_.danger)||(j==0&&map_.pendingManager));
        if(!game_->labels && !p.active && !warn) {
            r.dot(p.cx,p.cy,7,alpha(Night,174));
            r.dot(p.cx,p.cy,5,Paper,1.5f);
            r.dot(p.cx,p.cy,3,p.important?Gold:Mint);
            continue;
        }
        const Color bg=p.active||p.important?Gold:alpha(Navy,243),fg=p.active||p.important?Night:White;
        const float to=direction?y+p.h-2:y+2;
        const float tx=std::max(x+17,std::min(x+p.w-17,p.cx));
        r.line(p.cx,p.cy,tx,to,alpha(Night,163),4.5f);
        r.line(p.cx,p.cy,tx,to,Paper,2);
        r.dot(p.cx,p.cy,9,alpha(Night,156));
        r.dot(p.cx,p.cy,8,White,1.6f);
        r.dot(p.cx,p.cy,4.5f,p.active||p.important?Gold:Mint);
        if(p.active || (world && p.important)) r.dot(p.cx,p.cy,13+std::sin(clock()*2)*2,alpha(White,192),1.4f);
        r.shadow(x,y,p.w,p.h,5,49);r.round(x,y,p.w,p.h,5,bg);
        r.round(x,y,p.w,p.h,5,p.active?White:alpha(Paper,180),p.active?2.f:1.f);
        r.icon(dest.icon,x+16,y+p.h/2,17,p.active||p.important?Ink:Honey);
        r.label(dest.name,x+29,y+p.h/2,p.w-(big()?34.f:49.f),14,fg,Align::Center,true);
        if(!big()) r.label(to_string(j+1),x+p.w-18,y+p.h/2,16,11,p.active||p.important?Brass:Dim,Align::Center,true);
        if(warn) {r.dot(x+p.w-3,y+3,9,Warn);r.label("!",x+p.w-10,y+3,14,11,White,Align::Center,true);}
    }
    if(ease>0) r.rectangle(0,top(),viewW,height,alpha(Night,int(82*ease*ease)));
    r.clearClip();
    const float edge=18,ty=top()+14;
    const float control=big()?47.f:42.f;
    // Permanent breadcrumbs keep the room, its building and the surrounding
    // city accessible without a mode change or a second simulation session.
    const auto& market=markets()[map_.region];
    float crumbX=edge;
    auto crumb=[&](const std::string& name,Icon icon,bool here,Action act) {
        if((building || room) && viewW<990 && name!=buildingName(map_.building) && name!="企业园区" && !here) return;
        const float width=std::min(float(r.measure(name,14,0,true).width)+50,(viewW-210)/3);
        button(name,crumbX,ty,width,control,std::move(act),here?Style::Gold:Style::Glass,icon,false,14);
        crumbX+=width+7;
    };
    crumb("世界地图",Icon::Globe,world,[this]{place(Place::World);});
    if(!world) crumb(market.city,Icon::Pin,city,[this]{place(Place::City);});
    if(!world && !city) crumb("企业园区",Icon::Buildings,park,[this]{place(Place::Campus);});
    if(building || room) crumb(buildingName(map_.building),Icon::Briefcase,building,[this]{place(Place::Building);});
    if(room) crumb(roomName(map_.room,map_.workshop),Icon::Desk,true,[this]{centerMap();});
    if(park) button("我的办公桌",viewW-edge-161,ty,161,control,[this]{place(Place::Desk);},Style::Glass,Icon::Desk);
    else button(world?"返回园区":city?"返回世界":building?"返回园区":"返回楼层",viewW-edge-147,ty,147,control,[this]{
            if(map_.where==Place::World) place(Place::Campus);else leavePlace();
        },Style::Glass,Icon::Left);
    const float foot=bottom()-control-17;
    iconButton(Icon::Pin,game_->labels?"收起地名":"显示地名",viewW-edge-4*control-21,foot,control,
               [this]{game_->setLabels(!game_->labels);},game_->labels?Style::Glass:Style::Gold);
    iconButton(Icon::Minus,"缩小地图",viewW-edge-3*control-13,foot,control,[this]{zoom(-.22f,mapWidth()/2,(top()+bottom())/2);},Style::Glass,zoom_<=1.001f);
    iconButton(Icon::Refresh,"复位镜头",viewW-edge-2*control-6,foot,control,[this]{centerMap();},Style::Glass);
    iconButton(Icon::Plus,"放大地图",viewW-edge-control,foot,control,[this]{zoom(.22f,mapWidth()/2,(top()+bottom())/2);},Style::Glass,zoom_>=3.349f);
    if(city) {
        button("当地行业",edge,foot,146,control,[this]{showDialog(Dialog::Market);},Style::Primary,Icon::Globe);
        button("回到总部",edge+155,foot,145,control,[this]{place(Place::Campus);},Style::Glass,Icon::Sail);
    } else if(park && !bookWidth()) {
        const bool risk=map_.danger;
        const std::string text=s.ended?"查看挑战结果":risk?"业务 #"+to_string(risk_.company)+" 预计缺 "+cash(risk_.shortfall):
            !map_.owned?"查看投资权益":
            map_.signedOrder?"已签约  ·  查看合同":map_.pendingManager?"经理提案待审批":"本周订单待洽谈";
        const float width=std::min(viewW*.39f,float(r.measure(text,14,0,true).width)+83);
        button(text,edge,foot,width,control,[this,risk]{
            if(risk && !game_->state().ended) {
                selectCompany(risk_.company);amount_=risk_.shortfall;navigate(Page::Finance);
            } else if(game_->state().ended) showDialog(Dialog::Result);
            else if(!map_.owned) navigate(Page::Group);
            else if(map_.pendingManager&&!map_.signedOrder) navigate(Page::Manager);
            else navigate(Page::Orders,map_.signedOrder?1:0);
        },risk?Style::Danger:Style::Glass,risk?Icon::Alert:Icon::Folder,false,14);
        button("经理来信",edge+width+8,foot,134,control,[this]{navigate(Page::Manager);},Style::Glass,Icon::Mail,false,14);
    } else if(world) {
        const auto& port=markets()[map_.highlight<0?map_.region:map_.highlight];
        const float width=std::min(viewW-2*edge-control*4-42,big()?710.f:580.f);
        std::string industries;
        for(const char* id:port.sectors) {
            if(!industries.empty()) industries+="   /   ";
            industries+=sim::industryProfile(id).name;
        }
        r.round(edge,foot-7,width,control+13,11,alpha(Navy,227));
        r.icon(Icon::Globe,edge+25,foot+control*.5f,22,Gold);
        const std::string area=std::string(port.name)+" · "+port.city;
        const float split=float(r.measure(area,14,0,true).width)+62;
        r.label(area,edge+46,foot+control*.5f,split-48,14,Honey,Align::Left,true);
        r.rectangle(edge+split,foot+6,1,control-12,alpha(White,90));
        r.label(industries,edge+split+16,foot+control*.5f,width-split-30,14,White);
    } else if(!bookWidth()) {
        const float h=row(148),cw=std::min(viewW*.245f,big()?310.f:266.f);
        const float yy=bottom()-h-17;
        r.round(edge,yy,cw,h,12,alpha(Night,220));
        r.round(edge,yy,cw,h,12,alpha(White,57),1);
        r.label(game_->companyName(c->id),edge+17,yy+row(24),cw-34,15,Honey,Align::Left,true,true);
        const bool material=map_.workshop==Workshop::Stock;
        const std::string summary[]={"在办合同","业务资金",material?"现有库存":"已用产能"};
        const std::string values[]={to_string(map_.contractCount)+" 份",cash(c->cash),
            material?to_string(c->stock)+" 单位":to_string(c->used)+" / "+to_string(c->capacity)};
        for(int i=0;i<3;++i) {
            const float cy=yy+row(57.f+32*i);
            r.label(summary[i],edge+17,cy,cw*.45f,13,Dim);
            r.label(values[i],edge+cw*.44f,cy,cw*.56f-16,14,White,Align::Right,true);
        }
    }
    if(bookWidth()) {
        journal(viewW);
        if(!world && !city) {
            const auto label=std::string(gfx::seasonName(gfx::seasonOf(s.week)))+"季  ·  "+
                gfx::skyName(gfx::skyFor(game_->graphics.weather,s.week))+"   "+(sunHour()<10?"0":"")+
                to_string(int(sunHour()))+":"+(int(sunHour()*60)%60<10?"0":"")+to_string(int(sunHour()*60)%60);
            button(label,edge,foot,183,control,[this]{graphicTab_=1;showDialog(Dialog::Settings);},Style::Glass,Icon::Sun);
            if(viewW>790 && map_.highlight>=0)
                r.label(activity(map_),220,foot+control*.5f,viewW-440,13,White,Align::Center,true);
        }
    } else {
        const float px=viewW-65;
        iconButton(Icon::Book,"本周管理簿",px,ty+control+10,44,[this]{
            if(haveSpace_) {game_->graphics.panels=1;game_->storeDisplay();centerMap();}
            else showDialog(Dialog::Journal);
        },Style::Glass);
    }
}
} // namespace gui
