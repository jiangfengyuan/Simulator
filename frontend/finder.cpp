#include "app.hpp"
#include "business/desk.hpp"

#include <algorithm>

namespace gui {
using namespace theme;
namespace {
// This is strictly a destination index. Never bind a write, a signing action
// or the weekly settlement to a search result.
struct Destination {
    const char *name,*keywords,*key;
    Icon icon;
    Page page;
    int tab=0;
    Place place=Place::Campus;
    View view=View::Office;
    SDL_Scancode worldKey=SDL_SCANCODE_UNKNOWN;
};
const Destination destinations[]={
    {"洽谈订单","报价 普通单 加急单 客户 价格 dingdan order","F7",Icon::Folder,Page::Orders},
    {"履约合同","订单 跟踪 回款 到账 交付 hetong contract","",Icon::Book,Page::Orders,1},
    {"资源采购","订单 库存 备货 扩容 赊购 产能 caigou stock","",Icon::Box,Page::Orders,2},
    {"筹资与预算","现金 融资 贷款 还款 资金 财务 zijin cash","F8",Icon::Wallet,Page::Finance},
    {"往来账单","回款 到账 应收 应付 账期 资金 财务 zhangdan bills","",Icon::Bills,Page::Finance,1},
    {"资金流水","明细 现金 账本 财务 流水 liushui ledger","",Icon::Report,Page::Finance,2},
    {"经理提案与授权","收回 接管 审批 委托 提议 jingli manager","F3",Icon::People,Page::Manager},
    {"经理决策日志","执行 记录 原因 经理 log","",Icon::Archive,Page::Manager,1},
    {"扩张与投资","自建 并购 股权 收购 业务 集团 touzi invest","F4",Icon::Buildings,Page::Group},
    {"组织与资金池","资金 组织 集团 并入 总部 独立 pool","",Icon::Bank,Page::Group,1},
    {"本周经营周报","结算 财务 报告 zhoubao report","F5",Icon::Report,Page::Reports},
    {"经营挑战","目标 进度 挑战 期限 challenge","",Icon::Flag,Page::Reports,1},
    {"历史周报","结算 财务 报告 对比 历史 history","",Icon::Archive,Page::Reports,2},
    {"沙盒实验","复制 分支 市场 开发 沙盒 sandbox","F6",Icon::Lab,Page::Sandbox},
    {"经营终端","财务 公司 经营 总览 terminal","F2",Icon::Screen,Page::Dashboard,0,Place::Campus,View::Terminal},
    {"企业园区","地图 沙盘 园区 总部 公司 campus","F1",Icon::Buildings,Page::Dashboard,0,Place::Campus},
    {"我的办公桌","办公室 办公桌 desk","O",Icon::Desk,Page::Dashboard,0,Place::Desk},
    {"鹭湾市","城市 地图 鹭湾 城区 city","C",Icon::Pin,Page::Dashboard,0,Place::City},
    {"世界地图","世界 地图 地区 国家 world","M",Icon::Globe,Page::Dashboard,0,Place::World}
};

Destination worldPage(const char* name,const char* terms,const char* hint,Icon icon,SDL_Scancode key) {
    Destination item{name,terms,hint,icon,Page::Dashboard};
    item.worldKey=key;
    return item;
}
const Destination worldPages[]={
    worldPage("今日经营","今日 待办 开工 首页 today","F1",Icon::Desk,SDL_SCANCODE_F1),
    worldPage("客户报价","普通单 订单 客群 价格 采购 方案 备货 库存 dingdan offer","F2",Icon::Briefcase,SDL_SCANCODE_F2),
    worldPage("业务交付","订单 合同 回款 应收 收银 交货 催收 交付 huikuan jobs","F3",Icon::Box,SDL_SCANCODE_F3),
    worldPage("员工授权","岗位 招聘 经理 授权 预算 现金底线 接管 jingli staff","F4",Icon::People,SDL_SCANCODE_F4),
    worldPage("财务报表","借款 贷款 融资 还款 对账 资金日历 余额 账单 流水 zijin cash finance","F5",Icon::Report,SDL_SCANCODE_F5),
    worldPage("企业集团","投资 扩张 设点 持股 并购 集团 group","F6",Icon::Buildings,SDL_SCANCODE_F6),
    worldPage("城市市场","城市 市场 地图 世界 地区 国家 city market","F7",Icon::Globe,SDL_SCANCODE_F7),
    worldPage("三维沙盘","办公桌 建筑 进入 园区 总部 办公室 campus","F8",Icon::Full,SDL_SCANCODE_F8),
    worldPage("历史档案","本地历史 时代 史料 城市资料 history","H",Icon::Archive,SDL_SCANCODE_H),
    worldPage("经营指南","快捷键 新手 帮助 教学 help","F12",Icon::Book,SDL_SCANCODE_F12)
};

template<size_t N>
std::vector<const Destination*> filterPages(const Destination (&pages)[N],const std::string& query) {
    std::vector<const Destination*> found;
    for(const auto& item:pages) {
        if(query.empty() || SDL_strcasestr(item.name,query.c_str()) ||
           SDL_strcasestr(item.keywords,query.c_str()) || !SDL_strcasecmp(item.key,query.c_str()))
            found.push_back(&item);
    }
    return found;
}
std::vector<const Destination*> matches(const std::string& query,bool world) {
    return world?filterPages(worldPages,query):filterPages(destinations,query);
}
}

void App::openFinder() {
    if(dialog_!=Dialog::None || game_->pending() || input_!=Input::None) return;
    if(world_) {
        if(!world_->canFind()) return;
        world_->pause();
    } else if(home_ || !game_->loaded() || game_->page==Page::Industries) return;
    previousQuery_.clear();
    resultIndex_=0;
    activateInput(Input::Find,"");
}

void App::moveResult(int delta) {
    const auto count=int(matches(inputValue_,bool(world_)).size());
    if(previousQuery_!=inputValue_) resultIndex_=0;
    previousQuery_=inputValue_;
    if(count) resultIndex_=(resultIndex_+count+delta%count)%count;
}

void App::visitResult(int index) {
    if(input_!=Input::Find || !editing_.empty()) return;
    auto items=matches(inputValue_,bool(world_));
    if(previousQuery_!=inputValue_) index=0;
    if(index<0 || index>=int(items.size())) return;
    const auto& item=*items[index];
    cancelInput();
    if(world_) {
        if(world_->canFind()) world_->key(item.worldKey);
    } else if(item.page!=Page::Dashboard) navigate(item.page,item.tab);
    else if(item.view==View::Terminal) setView(View::Terminal);
    else place(item.place);
}

void App::finderDialog() {
    auto& r=*renderer_;
    const auto items=matches(inputValue_,bool(world_));
    const int count=int(items.size()),visible=big()?5:7;
    // Keep the field stationary while the result list grows and shrinks.
    const float rh=378.f/visible;
    const auto a=modal(716,count?220+rh*std::min(count,visible):490,"快速前往",Icon::Search,false,598);
    const float x=a.x+24,w=a.w-48,top=a.y+85;
    button("关闭  Esc",x+w-116,a.y+15,116,40,[this]{cancelInput();},Style::Ghost,Icon::Close,false,14);
    textField(x,top,w,"搜索页面，例如「回款」「经理」或 F7");
    if(inputValue_!=previousQuery_) {resultIndex_=0;previousQuery_=inputValue_;}
    const int first=std::max(0,std::min(resultIndex_-visible/2,count-visible));
    const float listY=top+72;
    for(int i=first;i<std::min(first+visible,count);++i) {
        const auto& item=*items[i];
        const float y=listY+(i-first)*rh,cy=y+rh*.5f;
        const bool active=i==resultIndex_;
        const bool over=hot(item.name,{x,y,w,rh},[this,i]{if(previousQuery_==inputValue_) visitResult(i);},!editing_.empty());
        if(active || over) r.round(x,y+2,w,rh-4,6,active?Deep:Foam);
        const auto tint=active?Honey:Teal;
        r.icon(item.icon,x+25,cy,21,tint);
        r.label(item.name,x+52,cy,w-202,16,active?White:Ink,Align::Left,active);
        if(*item.key) {
            std::string key=item.key;
#ifdef __APPLE__
            if(key.size()==2 && key[0]=='F' && key[1]>='1' && key[1]<='8') key="Cmd + "+key.substr(1);
            if(key=="F12") key="Cmd + ?";
#endif
            r.label(key,x+w-135,cy,79,14,active?Dim:Muted,Align::Right,true);
        }
        r.icon(Icon::Right,x+w-22,cy,16,tint);
    }
    if(!count) {
        r.icon(Icon::Search,x+w*.5f,a.y+263,38,Muted);
        r.heading("找不到相关页面",x,a.y+324,w,21,Pine,Align::Center);
        button("清空搜索",x+(w-184)/2,a.y+369,184,48,[this]{
#ifdef __APPLE__
            rememberEdit();
#endif
            inputValue_.clear();cursor_=0;selectAll_=false;inputError_.clear();
        },Style::Plain,Icon::Refresh,!editing_.empty());
    }
    const float fy=a.y+a.h-31;
    r.rectangle(x,fy-28,w,1,Line);
    r.label(inputError_.empty()?"方向键选择    Enter 前往    Esc 返回":inputError_,x,fy,w-125,13,
            inputError_.empty()?Muted:Warn);
    if(count) r.label(std::to_string(resultIndex_+1)+" / "+std::to_string(count),x+w-118,fy,118,14,Teal,Align::Right,true);
}
} // namespace gui
