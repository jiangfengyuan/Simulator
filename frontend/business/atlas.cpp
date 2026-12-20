#include "desk.hpp"
#include "route_arc.hpp"

#include <algorithm>
#include <cmath>

namespace gui {
using namespace theme;
using std::string;
using std::to_string;
namespace {
struct Triangle {short x1,y1,x2,y2,x3,y3;};
constexpr Triangle land[]={
#include "land.inc"
};
float column(float width) {return std::min(444.f,std::max(340.f,width*.338f));}
}
void WorldDesk::setup() {
    const float x=a.margin(),width=a.W()-x*2,b=column(width);
    r().rectangle(0,0,a.W(),65,Pine);
    r().icon(Icon::Sail,x+14,32,28,Gold);
    label("创办企业",x+41,32,146,23,White,true);
    const auto now=world::at(spec.year,1,1,8);
    const auto market=world::market(spec.city,now,spec.kind);
    const float art=std::min(396.f,width*.31f);
    cityscape({x+width-157-art,0,art,65},spec.city,spec.year,spec.kind,8,0,true,Pine);
    const float line=width-354-art;
    label(to_string(spec.year)+" 年    /    "+world::cityName(spec.city,now)+"    /    "+world::route(spec.kind).business,
        x+188,20,line,17,Honey,true);
    label("当地工资 "+market.econ.money.book+" "+world::number(market.wage)+" / 天    ·    租金 "+
        world::number(market.rent)+" / 天",x+188,45,line,14,White);
    button("返回主菜单",x+width-148,12,148,41,[this]{open(Home);},Style::Glass,Icon::Left);
    const auto& route=world::route(spec.kind);
    const float top=80,h=a.H()-top-16,L=x+16,B=b-32;
    a.panel(x,top,b,h);
    a.title("难度",L,top+27,82,Icon::Balance);
    const bool realistic=spec.difficulty==world::Difficulty::Realistic;
    choice({"默认经营","拟真经营"},realistic?1:0,L+85,top+9,B-85,[this](int i) {
        spec.difficulty=i?world::Difficulty::Realistic:world::Difficulty::Standard;
    },33);
    const float step=(B+5)/3;
    for(int i=0;i<6;++i) {
        const int year=world::Years[i];
        button(to_string(year),L+(i%3)*step,top+49+(i/3)*38,step-5,33,[this,year]{
            spec.year=year;listPage=0;
        },year==spec.year?Style::Selected:Style::Plain);
    }
    choice({"内地创业","当地创业","跨境创业"},int(spec.mode)==1?0:int(spec.mode)==0?1:2,L,top+134,B,[this](int i) {
        spec.mode=i==0?world::Mode::Mainland:i==1?world::Mode::Local:world::Mode::CrossBorder;
        if(i==0 && string(world::city(spec.city).iso)!="CN") spec.city=3;
        spec.partner=i==2?(spec.city==28?3:28):0;
        choosePartner=false;filter.clear();continent=-1;region.clear();listPage=0;archiveOnly=false;
    });
    const bool cross=spec.mode==world::Mode::CrossBorder;
    const float cell=cross?(B-6)*.5f:B;
    button("总部  "+string(world::cityName(spec.city,now)),L,top+181,cell,37,[this]{
        choosePartner=false;filter.clear();continent=-1;region.clear();listPage=0;archiveOnly=false;
    },!choosePartner?Style::Selected:Style::Plain,Icon::Pin);
    if(cross) button("伙伴  "+string(world::cityName(spec.partner,now)),L+cell+6,top+181,cell,37,[this]{
        choosePartner=true;filter.clear();continent=-1;region.clear();listPage=0;archiveOnly=false;
    },choosePartner?Style::Selected:Style::Plain,Icon::Link);
    if(!world::validateScenario(spec).empty()) {
        blocks(L,top,B,h);
        atlas(choosePartner?Partner:Headquarters);
        return;
    }
    button("经营路线  ·  "+string(route.business),L,top+233,B,43,[this]{popup(Routes);},Style::Primary,Icon::Briefcase);
    label(world::highBarrier(spec.kind)?"起步业务  ·  "+string(route.starter):string(route.customer)+"  /  "+route.product,
        L,top+297,B,15,Pine,true);
    label(route.risk,L,top+323,B,14,Muted);
    const float third=(B-12)/3;
    button(spec.name.empty()?"企业名":spec.name,L,top+349,third,36,[this]{
        edit("企业名称","可留空使用城市与行业命名，最多 96 字节。",spec.name,[this](const Text& v) {
            if(!world::readable(v,96)) return Text("请缩短企业名称并使用单行文字");
            spec.name=v;return Text{};
        });
    });
    button("存档名",L+third+6,top+349,third,36,[this]{
        edit("存档名称","1 至 48 位英文字母、数字、- 或 _。已存在的存档无法覆盖。",archiveName,[this](const Text& v){
            if(!world::validName(v)) return Text("请检查存档名格式");
            if(exists(world::storagePath(directory,v))) return Text("已有同名存档");
            archiveName=v;return Text{};
        });
    });
    button("种子 "+to_string(spec.seed),L+third*2+12,top+349,third,36,[this]{
        integer("世界种子","同一种子、开局条件和决定可重现相同的经营事件。",int(spec.seed),0,2147483647,
            [this](int i){spec.seed=unsigned(i);});
    });
    choice({"自由经营","26 周挑战"},spec.challenge?1:0,L,top+397,B,[this](int i){spec.challenge=i==1;});
    label(realistic?"无救助金，欠款逾期满 14 天会清算":"有周转缓冲，困难时可申请一次救助",
          L,top+h-94,B,14,realistic?Brass:Muted);
    if(h>=575) label(spec.challenge?"主营净利达本金一半，持续回款并清偿借款":"自由经营  ·  "+archiveName,
                     L,top+h-120,B,14,Muted);
    button("开业  ·  "+string(world::cityName(spec.city,now)),L,top+h-69,B,51,[this]{start(false);},
        Style::Gold,Icon::Play);
    atlas(choosePartner?Partner:Headquarters);
}
void WorldDesk::cities() {
    const float x=a.margin(),width=a.W()-x*2,b=column(width),L=x+16,B=b-32;
    const float top=134,h=a.H()-top-16;
    a.panel(x,top,b,h);
    const auto& c=world::city(destination);
    const bool international=!world::sameMarket(u().city,destination,w().now);
    const auto& route=world::route(kind);
    const auto data=world::market(destination,w().now,kind,world::pathAt(w(),destination));
    const auto transport=world::border(u().city,destination,w().now,u().kind,world::pathAt(w(),u().city));
    const auto issue=world::tradeStatus(u().city,destination,w().now,u().kind);
    const bool moving=u().standing==world::Standing::Review;
    auto reason=world::expansionBlock(w(),destination,kind,Op::Branch);
    const auto joint=world::expansionBlock(w(),destination,kind,Op::Joint);
    if(moving) {
        for(const auto& dest:w().sites)
            if(dest.city==destination && u().kind==dest.kind && world::trading(dest) &&
               dest.stopUntil<=w().now && world::operationBlock(w(),dest).empty()) reason.clear();
        if(destination==u().city) reason="请选择另一处经营市场";
    }
    a.title("拓展市场",L,top+28,B,Icon::Branch);
    label(string(world::cityName(u().city,w().now))+"  →  "+world::cityName(destination,w().now),L,top+65,B,20,Teal,true);
    label(to_string(world::distanceKm(u().city,c.id))+" 公里  ·  "+(international?"跨关税市场":"同一市场")+
        "  ·  参考到货 "+to_string(transport.transitHours)+" 小时",L,top+97,B,14,Muted);
    label("关税 "+world::pct(transport.duty)+"    换汇费 "+world::pct(transport.fee)+
         (transport.agency?"    代理费 "+world::pct(transport.agency):"    折算率 "+world::number(transport.rate,6)),
         L,top+126,B,14,Muted);
    if(!international) {
        label("同一市场内经营，无需指定跨境伙伴。",L,top+157,B,14,Teal,true);
        label(moving?"请核对迁入条件。":u().partner?"已保留原贸易伙伴。":"可直接核对新网点的投入和筹备时间。",
              L,top+191,u().partner?B*.6f:B,14,Muted);
    } else {
        label(issue.empty()?(u().kind==world::Retail?"从该市场采购，货物在途时无法出售":"新业务将面向该市场，原有合同维持原条件"):issue,
              L,top+157,B,14,issue.empty()?Teal:Brass);
    }
    if(!moving) {
        if(international && issue.empty() && u().partner!=c.id)
            act("设为贸易伙伴",L,top+178,B*.6f-4,39,Op::Partner,0,c.id,0,Style::Selected);
        if(u().partner) act("恢复本地",L+B*.6f+4,top+178,B*.4f-4,39,Op::Partner);
    }
    r().rectangle(L,top+232,B,1,Line);
    if(moving) label("迁入核验  ·  "+string(route.business),L,top+265,B,17,Teal,true);
    else button("新网点  ·  "+string(route.business),L,top+245,B,39,[this]{popup(Routes);},Style::Plain,Icon::Briefcase);
    a.valueLine("装修设备投入",money(world::entryQuote(w(),destination,kind)),L,top+307,B,Teal,true);
    a.valueLine("当地每日开销",data.econ.money.book+" "+world::number(data.wage+data.rent),L,top+335,B);
    a.valueLine("可用于扩张",money(world::freeForGrowth(w())),L,top+363,B,Teal);
    label("已预留待付合同与未来七日周转资金",L,top+390,B,14,Muted);
    const int days=world::chronicle::processingDays(c.id,w().now,kind,!world::sameMarket(w().spec.city,c.id,w().now));
    label(reason.empty()?"新设筹备约 "+to_string(days?days:7)+(days?" 天，按调查案例":" 天，模型假设"):reason,
          L,top+h-87,B,14,reason.empty()?Muted:Warn);
    if(moving && reason.empty())
        act("转往"+string(world::cityName(c.id,w().now))+"经营",L,top+h-65,B,46,Op::Relocate,0,c.id,0,Style::Primary);
    else if(!moving && !world::pendingDecision(w()) && world::trading(u())) {
        if(reason.empty()) act("在"+string(world::cityName(c.id,w().now))+"设点",L,top+h-65,
            joint.empty()?B*.59f:B,46,Op::Branch,0,c.id,kind,Style::Primary);
        if(joint.empty()) act("合营 40%",L+B*.59f+6,top+h-65,B*.41f-6,46,Op::Joint,0,c.id,kind,Style::Selected);
    }
    if(!reason.empty() && (moving || !joint.empty()))
        button("查看投资条件",L,top+h-65,B,46,[this]{showHistory(destination,kind,2);},Style::Plain,Icon::Book);
    atlas(Expansion);
}
void WorldDesk::atlas(Purpose mode) {
    purpose=mode;
    const bool live=mode==Expansion;
    const int place=live?destination:mode==Partner?spec.partner:spec.city;
    const auto now=live?w().now:world::at(spec.year,1,1,8);
    const int home=live?u().city:mode==Partner?spec.city:0;
    const int k=live?kind:spec.kind;
    const auto path=live?world::pathAt(w(),place):world::Path{};
    const auto& c=world::city(place);
    const auto data=world::market(place,now,k,path);
    const auto& eco=data.econ;
    const auto& money=eco.money.book;
    const float margin=a.margin(),width=a.W()-margin*2,x=margin+column(width)+16,b=margin+width-x;
    const float y=live?134.f:80.f,h=a.H()-y-16,L=x+14,B=b-28;
    a.panel(x,y,b,h);
    const auto reason=[&](int id) {
        if(mode==Partner) return world::tradeStatus(home,id,now,k);
        if(mode==Headquarters && spec.mode==world::Mode::Mainland && string(world::city(id).iso)!="CN")
            return Text("内地创业仅限中国内地，选择「当地创业」可在该市开业");
        if(live) {
            if(u().tradeReview) return world::tradeStatus(home,id,now,u().kind);
            if(u().standing==world::Standing::Review && id!=home)
                for(const auto& dest:w().sites)
                    if(dest.city==id && dest.kind==u().kind && world::trading(dest) && dest.stopUntil<=now &&
                       world::operationBlock(w(),dest).empty()) return Text{};
            return world::expansionBlock(w(),id,k,Op::Branch);
        }
        return world::eligibility(id,now,k,path);
    };
    auto ids=world::search(filter,continent,region);
    ids.erase(std::remove_if(ids.begin(),ids.end(),[&](int id){
        return world::chronicle::reserved(id)!=archiveOnly;
    }),ids.end());
    const auto total=ids.size();
    std::vector<bool> available(world::CityCount+1);
    int ok=0;
    for(int id:ids) if(reason(id).empty()) {available[id]=true;++ok;}
    if(unlockedOnly) ids.erase(std::remove_if(ids.begin(),ids.end(),[&](int id){return !available[id];}),ids.end());
    const string target=mode==Headquarters?"总部":mode==Partner?"伙伴":"目标";
    button(filter.empty()?"搜索城市、国家或编号":"查找  "+filter,L,y+11,B-351,35,[this]{
        edit("检索城市","输入地名、国家或地区、编号。搜索预留城市可单独查档。留空返回首发列表。",filter,[this](const Text& v){
            if(!world::readable(v,96)) return Text("请缩短搜索词");
            filter=v;listPage=0;continent=-1;region.clear();
            auto matches=world::search(v);
            archiveOnly=!v.empty() && !matches.empty() && std::all_of(matches.begin(),matches.end(),world::chronicle::reserved);
            if(archiveOnly || matches.size()==1) unlockedOnly=false;
            if(!v.empty() && matches.size()==1) {
                if(purpose==Headquarters) spec.city=matches.front();
                else if(purpose==Partner) spec.partner=matches.front();
                else destination=matches.front();
            }
            return Text{};
        });
    },Style::Plain,Icon::Pin);
    button(region.empty()?"同一地区":region+" 地区",L+B-345,y+11,108,35,[this,place]{
        region=region.empty()?world::city(place).iso:"";listPage=0;continent=-1;filter.clear();
    },region.empty()?Style::Plain:Style::Selected);
    button("只看可选",L+B-231,y+11,108,35,[this]{unlockedOnly=!unlockedOnly;listPage=0;},
        unlockedOnly?Style::Selected:Style::Plain,Icon::None,archiveOnly);
    button("清除筛选",L+B-117,y+11,117,35,[this]{filter.clear();continent=-1;region.clear();listPage=0;archiveOnly=false;unlockedOnly=false;},Style::Ghost,Icon::Refresh);
    std::vector<Text> areas;
    for(int i=-1;i<6;++i) areas.emplace_back(world::continent(i));
    choice(areas,continent+1,L,y+53,B-117,[this](int i){continent=i-1;listPage=0;region.clear();filter.clear();},31);
    button(archiveOnly?"返回首发":"预留档案",L+B-111,y+53,111,31,[this]{
        archiveOnly=!archiveOnly;unlockedOnly=false;listPage=0;filter.clear();continent=-1;region.clear();
    },archiveOnly?Style::Selected:Style::Plain,Icon::Book);
    const float mapH=std::min(B*.45f,std::max(150.f,h-356));
    const Rect area{L,y+94,B,mapH};
    const bool pair=mode==Headquarters && spec.mode==world::Mode::CrossBorder && spec.partner;
    atlasMap(area,now,ids,place,pair?spec.partner:home,pair?world::validateScenario(spec).empty():reason(place).empty());
    button(atlasCamera.scale>1?"全图":"放大",L+B-77,area.y+8,69,31,[this]{
        const bool enlarge=atlasCamera.scale==1;
        atlasCamera={};
        if(enlarge) atlasCamera.scale=4.1f;
    },Style::Glass);
    const float detail=y+h-132;
    const float rowTop=area.y+area.h+44;
    const int rows=std::max(1,int((detail-rowTop-2)/35)),per=rows*4,pages=std::max(1,(int(ids.size())+per-1)/per);
    listPage=std::min(listPage,pages-1);
    const auto countLabel=archiveOnly?"预留 "+to_string(total)+"  ·  仅供查档":
        target+"  ·  首发 "+to_string(total)+"  ·  可选 "+to_string(ok);
    label(countLabel+"  ·  "+to_string(listPage+1)+" / "+to_string(pages)+" 页",
        L,rowTop-23,B-224,14,Pine,true);
    button("上一页",L+B-210,rowTop-39,102,31,[this]{--listPage;},Style::Ghost,Icon::Left,listPage==0);
    button("下一页",L+B-103,rowTop-39,103,31,[this]{++listPage;},Style::Ghost,Icon::Right,listPage+1==pages);
    if(ids.empty()) label("没有匹配的城市，请更换搜索词或清除筛选。",L,rowTop+16,B,14,Muted);
    for(int i=0;i<per && i+listPage*per<int(ids.size());++i) {
        const int id=ids[i+listPage*per];
        const float cell=(B+5)/4;
        const auto name=string(world::cityName(id,now))+(world::chronicle::reserved(id)?" · 预留":"");
        button(name,L+cell*(i%4),rowTop+(i/4)*35,cell-5,31,[this,id,mode]{
            if(mode==Headquarters) spec.city=id;
            else if(mode==Partner) spec.partner=id;
            else destination=id;
        },place==id?Style::Selected:Style::Plain,available[id]?Icon::None:Icon::Lock);
    }
    r().rectangle(L,detail,B,1,Line);
    label(string(world::cityName(place,now))+"  ·  "+world::marketName(place,now)+"  ·  "+c.english+"  #"+to_string(place),
        L,detail+23,B*.64f,17,Teal,true);
    label(world::currencyName(place,now),L+B*.65f,detail+23,B*.35f,14,Brass,true,Align::Right);
    const auto issue=reason(place);
    const auto gate=mode==Partner || (live && u().tradeReview)?world::chronicle::trade(home,place,now,k):
        live?world::chronicle::evaluate(w().spec.city,place,now,k,world::chronicle::Action::Branch):
             world::chronicle::evaluate(place,place,now,k,world::chronicle::Action::Local);
    label(issue.empty()?string(gate.form)+"    "+(mode==Partner?"请核对交易和银行凭证":
        (live?"当地参考资本 ":"启动资本 ")+money+" "+world::number(live?data.capital:world::openingCapital(spec))+
        "    工资 "+world::number(data.wage)+" / 天"):issue,
        L,detail+51,B,14,issue.empty()?Ink:Warn);
    label("客源 "+to_string(data.reach)+"    竞争 "+to_string(data.competition)+"    人才 "+to_string(data.talent)+
          "    贷款 "+world::pct(eco.lending)+"    增长 "+world::pct(eco.growth)+"    模拟税负 "+world::pct(data.tax),
          L,detail+80,B-151,14,Ink);
    label(world::provenance(eco),L,detail+108,B-151,13,Muted);
    button("历史档案",L+B-143,detail+73,143,44,[this,place,k]{showHistory(place,k);},Style::Selected,Icon::Book);
}
void WorldDesk::atlasMap(Rect area,Tick now,const std::vector<int>& ids,int pick,int home,bool allowed) {
    auto& g=r();
    g.clip(area);
    g.gradient(area.x,area.y,area.w,area.h,rgb(179,212,210),rgb(144,191,187));
    auto& camera=atlasCamera;
    const float scale=std::min(area.w/360,area.h/151)*camera.scale;
    const bool zoomMap=camera.scale>1;
    if(camera.subject!=pick || !SDL_RectsEqualFloat(&camera.bounds,&area)) {
        const auto& focus=world::city(pick);
        camera.bounds=area;camera.subject=pick;
        camera.dx=zoomMap?-focus.lon*.001f*scale:0;
        camera.dy=(zoomMap?focus.lat*.001f:11)*scale;
    }
    const float cx=area.x+area.w/2+camera.dx;
    const float cy=area.y+area.h/2+camera.dy;
    const auto point=[&](int id) {
        auto& c=world::city(id);
        return Point{cx+c.lon*.001f*scale,cy-c.lat*.001f*scale};
    };
    auto selectedPoint=point(pick);
    const auto grid=alpha(Pine,32);
    for(int m=-180;m<=180;m+=30) g.line(cx+m*scale,area.y,cx+m*scale,area.y+area.h,grid,1);
    for(int n=-90;n<=90;n+=30) g.line(area.x,cy+n*scale,area.x+area.w,cy+n*scale,grid,1);
    // One land mesh submission even on the SDL compatibility renderer.
    // Filtering, hovering and advancing time don't move the coast. Reuse
    // the same storage during a continuous trackpad gesture.
    auto& mesh=coastline.vertices;
    if(coastline.x!=cx || coastline.y!=cy || coastline.scale!=scale) {
        coastline.x=cx;coastline.y=cy;coastline.scale=scale;
        mesh.clear();
        mesh.reserve(sizeof(land)/sizeof(Triangle)*3);
        auto append=[&](short x,short y) {
            mesh.push_back({{cx+x*scale*.01f,cy+y*scale*.01f},{.965f,.928f,.808f,1.f},{}});
        };
        for(const auto& t:land) {append(t.x1,t.y1);append(t.x2,t.y2);append(t.x3,t.y3);}
    }
    a.surface_->geometry(mesh.data(),int(mesh.size()),nullptr,0);
    int closest=0;
    float best=144;
    for(int id:ids) {
        auto pt=point(id);
        if(!SDL_PointInRectFloat(&pt,&area)) continue;
        g.dot(pt.x,pt.y,zoomMap?3.f:1.8f,alpha(Teal,180));
        const float dx=pt.x-a.mouseX_,dy=pt.y-a.mouseY_,d=dx*dx+dy*dy;
        if(d<best) {best=d;closest=id;}
    }
    if(home && home!=pick) {
        auto pt=point(home);
        if(home!=linkFrom || pick!=linkTo) {
            linkFrom=home;linkTo=pick;
            marketLink.reset();
            a.animate(marketLink,0);
        }
        const float shown=a.animate(marketLink,1,585);
        auto coord=[](int id) {
            const auto& c=world::city(id);
            return gui::atlas::Coord{c.lon*.001,c.lat*.001};
        };
        // Show a comparison, never imply that a blocked route is operating.
        int segment=0;
        gui::atlas::connection(coord(home),coord(pick),[&](gui::atlas::Coord p,gui::atlas::Coord q,float phase) {
            if(!allowed && (++segment%2)) return;
            const Point from{cx+float(p.lon)*scale,cy-float(p.lat)*scale};
            const Point to{cx+float(q.lon)*scale,cy-float(q.lat)*scale};
            const bool revealed=phase<=shown+.002f;
            g.line(from.x,from.y,to.x,to.y,alpha(Paper,202),4.f);
            g.line(from.x,from.y,to.x,to.y,allowed?(revealed?Teal:alpha(Teal,65)):Warn,2.25f);
        });
        g.dot(pt.x,pt.y,5,Navy);g.dot(pt.x,pt.y,3,Gold);
        if(std::hypot(pt.x-selectedPoint.x,pt.y-selectedPoint.y)>105) {
            const string name=world::cityName(home,now);
            const float width=std::min(138.f,float(g.measure(name,13,0,true).width+16));
            const float x=std::max(area.x,std::min(pt.x-width*.5f,area.x+area.w-width));
            const float y=pt.y+36<area.y+area.h?pt.y+9:pt.y-34;
            if(SDL_PointInRectFloat(&pt,&area)) {
                g.round(x,y,width,25,4,Navy);
                label(name,x+4,y+12,width-8,13,Honey,true,Align::Center);
            }
        }
    } else {
        linkFrom=linkTo=0;
    }
    if(playing()) for(const auto& office:w().sites) {
        const auto pt=point(office.city);g.dot(pt.x,pt.y,4,Pine);g.dot(pt.x,pt.y,2,Mint);
    }
    g.dot(selectedPoint.x,selectedPoint.y,9,alpha(Warn,55));
    g.dot(selectedPoint.x,selectedPoint.y,5,Warn);g.dot(selectedPoint.x,selectedPoint.y,2,White);
    bool hover=closest && a.hot("定位城市",area,[this,closest]{
        if(purpose==Headquarters) spec.city=closest;
        else if(purpose==Partner) spec.partner=closest;
        else destination=closest;
    });
    const int marker=hover?closest:pick;
    const Point pt=point(marker);
    if(!SDL_PointInRectFloat(&pt,&area)) {g.clearClip();return;}
    const string name=world::cityName(marker,now);
    const float width=std::min(152.f,std::max(65.f,float(g.measure(name,14,0,true).width+24)));
    const float left=std::min(area.x+area.w-width-4,std::max(area.x+4,pt.x-width/2));
    const float ty=pt.y<area.y+39?pt.y+9:pt.y-36;
    g.round(left,ty,width,27,4,Pine);
    label(name,left+4,ty+13,width-8,14,White,true,Align::Center);
    g.clearClip();
}
void WorldDesk::routes() {
    const bool restart=playing() && w().bankrupt;
    auto box=a.modal(1140,650,restart?"重新创业  /  保留失败经历和世界进程":"选择经营路线  /  22 个行业",Icon::Briefcase,false);
    const float x=box.x+20,y=box.y,b=box.w-40,step=(b+9)/3,dh=(box.h-165)/4;
    const auto time=playing()?w().now:world::at(spec.year,1,1,8);
    const int place=restart?w().spec.city:playing()?destination:spec.city;
    const int active=playing()?kind:spec.kind;
    for(int i=0;i<12;++i) {
        const int k=routePage*12+i;
        const auto& rt=world::route(k);
        auto disabled=playing() && !restart?world::expansionBlock(w(),place,k,Op::Branch):
                                               world::eligibility(place,time,k);
        if(playing() && !restart && world::expansionBlock(w(),place,k,Op::Joint).empty()) disabled.clear();
        const float l=x+(i%3)*step,t=y+82+(i/3)*dh,width=step-9,h=dh-8;
        const bool over=disabled.empty() && a.hot(rt.business,{l,t,width,h},[this,k]{chooseRoute(k);});
        r().round(l,t,width,h,5,over || k==active?Foam:Linen);
        r().round(l,t,width,h,5,over || k==active?Teal:Line,1);
        const float art=std::min(68.f,h-20);
        r().sectorArt(world::financial(k)?world::Bank:k,{l+9,t+(h-art)/2,art,art},5);
        const float L=l+art+18,B=width-art-27;
        label(rt.business,L,t+h*.23f,B-19,16,disabled.empty()?Pine:Muted,true);
        if(!disabled.empty()) r().icon(Icon::Lock,l+width-18,t+h*.23f,16,Brass);
        label(rt.industry,L,t+h*.5f,B,13,Muted);
        label(!disabled.empty()?disabled:world::highBarrier(k)?"起步  ·  "+string(rt.starter):string(rt.customer)+"  /  "+rt.product,
              L,t+h*.77f,B,13,!disabled.empty()?Warn:Brass);
    }
    choice({"01 – 12","13 – 24"},routePage,x,y+box.h-65,290,[this](int n){routePage=n;},41);
    label("所选城市  ·  "+string(world::cityName(place,time))+"    "+world::stamp(time,false),x+315,y+box.h-45,b-493,15,Muted);
    button("返回",x+b-145,y+box.h-65,145,41,[this]{popup(None);},Style::Plain,Icon::Left);
}
void WorldDesk::chooseRoute(int k) {
    if(playing() && w().bankrupt) {propose(Op::Restart,0,0,k,"以"+string(world::route(k).business)+"重新开业");return;}
    if(playing()) kind=k;
    else spec.kind=k;
    listPage=0;popup(None);
}
} // namespace gui
