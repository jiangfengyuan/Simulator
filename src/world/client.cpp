#include "client.hpp"
#include "engine.hpp"
#include "dbpath.hpp"

#include <algorithm>
#include <sstream>

namespace world {
using std::string;
using std::to_string;
namespace {
bool whole(const string& text,Amount& n) {
    if(text.empty() || text.size()>16 || text.find_first_not_of("0123456789")!=string::npos) return false;
    n=std::stoll(text);
    return n<=MaxAmount;
}
}
bool ordinaryDirectory(const string& path) {
#ifdef _WIN32
    const auto attributes=GetFileAttributesW(dbpath::widePath(path).c_str());
    return attributes!=INVALID_FILE_ATTRIBUTES && (attributes&FILE_ATTRIBUTE_DIRECTORY) &&
           !(attributes&FILE_ATTRIBUTE_REPARSE_POINT);
#else
    struct stat info{};
    return lstat(path.c_str(),&info)==0 && S_ISDIR(info.st_mode);
#endif
}
bool validName(const std::string& slot) {
    return !slot.empty() && slot.size()<=48 &&
        slot.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-_")==string::npos;
}
std::string storagePath(const string& directory,const string& slot) {
    engine::require(validName(slot),"存档名限 1–48 个英文字母、数字、短横线和下划线");
    return directory+(directory.empty() || directory.back()=='/' || directory.back()=='\\'?"":"/")+
           "world-"+slot+".sqlite3";
}
bool parseAmount(const std::string& value,Amount& a) {
    const auto pos=value.find('.');
    if(pos==string::npos) {
        if(!whole(value,a) || a>MaxAmount/100) return false;
        a*=100;return true;
    }
    Amount fraction=0;
    auto dec=value.substr(pos+1);
    if(dec.size()==1) dec+='0';
    if(dec.size()!=2 || !whole(value.substr(0,pos),a) || !whole(dec,fraction) || a>(MaxAmount-fraction)/100) return false;
    a=a*100+fraction;return true;
}
bool parseSetting(Options& o,const string& key,const string& value,string& error) {
    auto& s=o.spec;
    auto failed=[&](const string& why){error=why;return false;};
    Amount n=0;
    if(key=="--slot") {
        if(!validName(value)) return failed("存档名请使用 1–48 位字母、数字、- 或 _");
        o.slot=value; o.explicitSlot=true;
        return true;
    }
    if(key=="--start") {
        s.kind=findRoute(value);
        if(s.kind<0) return failed("未知业务路线");
    } else if(key=="--start-year" || key=="--year") {
        if(!whole(value,n) || n>2400) return failed("起始年份错误");
        s.year=int(n);
    } else if(key=="--city" || key=="--partner-city") {
        const int id=findCity(value);
        if(id==0) return failed("城市不明确，请使用城市编号或中英文全名");
        if(key=="--city") {
            s.city=id;
            if(!o.explicitMode && !s.partner) s.mode=std::string(city(id).iso)=="CN"?Mode::Mainland:Mode::Local;
        } else {s.partner=id;if(!o.explicitMode) s.mode=Mode::CrossBorder;}
    } else if(key=="--difficulty") {
        if(value=="standard") s.difficulty=Difficulty::Standard;
        else if(value=="realistic") s.difficulty=Difficulty::Realistic;
        else return failed("经营难度为 standard 或 realistic");
    } else if(key=="--mode") {
        if(value=="mainland") s.mode=Mode::Mainland;
        else if(value=="local") s.mode=Mode::Local;
        else if(value=="cross-border") s.mode=Mode::CrossBorder;
        else return failed("模式为 mainland、local 或 cross-border");
        o.explicitMode=true;
    } else if(key=="--seed") {
        if(!whole(value,n) || n>4294967295LL) return failed("随机种子无效");
        s.seed=static_cast<std::uint32_t>(n);
    } else if(key=="--name") {
        if(!readable(value,96)) return failed("企业名称无效");
        s.name=value;
    } else return failed("无法识别选项 "+key);
    o.newWorld=true;
    return true;
}
string summary(const World& w,int id) {
    const auto* u=site(w,id);
    if(!u) return "网点不存在\n";
    const auto q=feasibleOffer(w,id,false);
    std::ostringstream out;
    out<<stamp(w.now)<<" · "<<cityName(u->city,w.now)<<" · "<<route(u->kind).business
       <<" / "<<productName(*u)<<" · #"<<id<<(w.spec.difficulty==Difficulty::Realistic?" · 拟真":" · 默认")
       <<"\n现金 "<<cash(w,w.book.cash())
       <<"  收入 "<<cash(w,w.book.income())<<"  利润 "<<cash(w,w.book.profit())
       <<"  库存 "<<u->stock<<"  可用工位 "<<q.capacity-q.used<<"/"<<q.capacity<<"\n";
    if(!q.reason.empty()) out<<q.reason<<"\n";
    else out<<q.buyer<<" · "<<q.product<<" × "<<q.units<<q.unit<<(q.mandated?"  合作服务费 ":"  收入 ")
            <<cash(w,q.mandated?q.service:q.total)<<"  预计贡献 "<<cash(w,q.contribution)<<"  "
            <<(q.mandated && u->kind==Bank?"递交通过即结算":"交付后 "+to_string(q.term)+" 日结算")<<"\n";
    if(q.reason.empty()) {
        out<<breakEven(w,id,q)<<"　预计回款 "<<stamp(q.receipt)<<"\n";
        if(!q.starter && u->kind==Bank)
            out<<(q.mandated?"合作银行出资 ":"自有资金放款 ")<<cash(w,q.principal)
               <<"　年利率 "<<pct(u->rate)<<"　期限 "<<q.term<<" 天　逾期概率 "<<pct(q.defaultBps)
               <<"　违约损失率 "<<pct(q.lgd)<<"　预计损失 "<<cash(w,q.riskLoss)<<"\n";
        if(q.lapseBps) out<<"退保估计 "<<pct(q.lapseBps)<<"　预计冲回 "<<cash(w,q.riskLoss)<<"\n";
        out<<tradingAdvice(w,id,q)<<"\n";
    }
    const auto urgent=workQueue(w,id,w.attentionJob,5);
    for(std::size_t i=0;i<urgent.size() && i<4;++i) {
        const auto& j=*urgent[i];
        out<<describe(w,j)<<"  "<<status(w,j)
           <<(j.deadline && engine::beforeDelivery(j.stage)?" · 交付截止 "+stamp(j.deadline):"")<<"\n";
    }
    if(urgent.size()>4) out<<"其余未结清业务可输入 jobs 查看。\n";
    const auto gap=w.bankrupt?0:sevenDayGap(w);
    if(gap) out<<"七日资金缺口 "<<cash(w,gap)<<"，输入 insights 核对。\n";
    const auto change=adjustment(w,id);
    if(!change.title.empty()) out<<change.reason<<"　输入 adjust 预览。\n";
    const auto owner=attentionSite(w);
    out<<message(w)<<"\n下一步  ";
    if(owner && owner!=id) out<<"输入 unit "<<owner<<" 切换到待处理网点";
    else if(!change.title.empty()) out<<"输入 adjust 复核建议，或输入 next 保持原策略";
    else if(u->authorized==ManageAll && w.attention.empty() && !w.bankrupt)
        out<<"已全程委托，输入 days 1 经营一天，或 days 7 经营一周";
    else out<<nextStep(w,id);
    out<<"\n";
    return out.str();
}
} // namespace world
