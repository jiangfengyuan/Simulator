#include "group.hpp"
#include <algorithm>
#include <set>
#include <stdexcept>

namespace group {
// Validate the entire string; byte truncation could leave half of a CJK character.
bool validCompanyName(const std::string& name) {
    if(name.size()>384) return false;
    for(size_t i=0; i<name.size();) {
        const unsigned char lead=name[i++];
        if(lead<0x80) {
            if(lead<0x20 || lead==0x7f) return false;
            continue;
        }
        if(lead<0xc2 || lead>0xf4) return false;
        const int n=lead<0xe0 ? 1 : lead<0xf0 ? 2 : 3;
        unsigned cp=lead & (0x3fu >> n);
        for(int k=0;k<n;++k) {
            if(i>=name.size()) return false;
            const unsigned char next=name[i++];
            if((next&0xc0)!=0x80) return false;
            cp=cp*64+(next&0x3f);
        }
        if(cp<0xa0 || (n==2 && cp<0x800) || (n==3 && cp<0x10000) ||
           (cp>=0xd800 && cp<=0xdfff) || cp>0x10ffff || cp==0x2028 || cp==0x2029) return false;
    }
    return true;
}
namespace {
const Money maxCash = 1000000000000000LL;
using sim::maxWeek;
bool bounded(Money x, Money max = maxCash) { return x >= -max && x <= max; }
bool known(const std::string& id) {
    for (const auto& p : sim::sectors()) if (p.id == id) return true;
    return false;
}
Company* lookup(State& s,int id) {
    for (auto& c : s.companies) if (c.id == id) return &c;
    return nullptr;
}
int account(const State& s,int id) {
    const auto* c = find(s,id);
    return !id || (c && c->org == Org::Division) ? 1 : id;
}
bool validSigner(const State& s,const Contract& c) {
    if(c.legacy) return c.signer==0;
    const auto* unit=find(s,c.unit);
    // An existing division can carry both its own pre-merger obligations and new head-office contracts.
    return unit && (c.signer==c.unit || (c.signer==1 && unit->org==Org::Division));
}
bool mayShare(const State& s,int buyer,int source) {
    if(buyer==source) return true;
    if(stake(s,buyer)!=100 || stake(s,source)!=100) return false;
    int a=account(s,buyer), b=account(s,source);
    if(a==b) return true;
    const auto* x=find(s,a); const auto* y=find(s,b);
    return x && y && x->org==Org::Pool && y->org==Org::Pool;
}
void record(State& s,int unit,int other,int contract,const std::string& kind,Money amount) {
    s.ledger.push_back({s.week,unit,other,contract,kind,amount});
}
void post(State& s,int unit,Money delta,const std::string& kind,int contract=0,int other=0) {
    auto* wallet = lookup(s,account(s,unit));
    wallet->cash += delta;
    record(s,unit,other,contract,kind,delta);
}
bool refuse(std::string& reason,const std::string& msg) { reason=msg; return false; }
void log(State& s,int id,const std::string& action,const std::string& message,Money change) {
    s.audit.push_back({s.week,id,"player",action,"executed",message,"",change,change});
}
template<typename T> void keepTail(std::vector<T>& v,std::size_t n,long long& base) {
    if (v.size() > n) {
        base+=static_cast<long long>(v.size()-n);
        v.erase(v.begin(),v.end()-static_cast<typename std::vector<T>::difference_type>(n));
    }
}
void trim(State& s) {
    keepTail(s.audit,2048,s.auditBase); keepTail(s.ledger,4096,s.ledgerBase);
    keepTail(s.reports,104,s.reportBase);
}
bool goodTerms(const Terms& t) {
    return t.units>=1 && t.units<=10 && t.price>=60 && t.price<=150 &&
           t.advance>=0 && t.advance<=80 && t.delivery>=0 && t.delivery<=4;
}
bool goodPolicy(const Policy& p) {
    return p.priority>=0 && p.priority<=100 && p.capacity>=0 && p.capacity<=100 &&
           p.limit>=0 && p.limit<=maxCash && p.reserve>=0 && p.reserve<=maxCash;
}
Money baseValue(const sim::IndustryProfile& p) { return 3LL*p.outlay+2LL*p.overhead; }
Money totalDebt(const State& s) {
    Money n=0;
    for (const auto& c : s.companies) if (stake(s,c.id)>50) n+=c.debt;
    return n;
}
Money moneyDue(Money principal) { return (principal+99)/100; }
bool positive(Money n) {return n>0 && n<=maxCash;}
bool budgetAllows(const Company& c, Money amount) {
    return amount>=0 && amount<=maxCash-c.spent &&
           (c.weeklyBudget==-1 || amount<=c.weeklyBudget-c.spent);
}
bool mutate(State&,const Command&,std::string&,bool);
}

const Company* find(const State& s,int id) {
    for (const auto& c : s.companies) if(c.id==id) return &c;
    return nullptr;
}
int stake(const State& s,int id) {
    if (id==1) return 100;
    for (const auto& h:s.holdings) if(h.unit==id) return h.percent;
    return 0;
}
Resource resourceType(const std::string& sector) {
    if(sector=="retail" || sector=="wholesale" || sector=="food" || sector=="agriculture")
        return Resource::Stock;
    if(sector=="manufacturing" || sector=="energy" || sector=="mining" ||
       sector=="construction" || sector=="environment" || sector=="logistics" ||
       sector=="telecom" || sector=="rental") return Resource::Equipment;
    return Resource::Hours;
}
Money usable(const State& s,int unit) {
    const auto* c=find(s,account(s,unit)); if (!c) return 0;
    if(c->org!=Org::Pool) return c->cash;
    Money n=0; for(const auto& b:s.companies) if(b.org==Org::Pool) n+=b.cash;
    return n;
}
Money groupCash(const State& s) {
    Money n=0; for(const auto& c:s.companies) if(stake(s,c.id)>50) n+=c.cash;
    return n;
}
State start(const std::string& sector) {
    if(!known(sector)) throw std::invalid_argument("未知行业");
    State s; Company c; c.id=1; c.sector=sector; c.cash=120000;
    s.companies.push_back(c); return s;
}
bool validRecord(const Contract& c) {
    if(c.id<1 || c.id>=1000000000 || c.total<=0 || c.total>maxCash || c.cost<0 || c.cost>maxCash ||
       c.due<1 || c.due>maxWeek+16 || !goodTerms(c.terms)) return false;
    if(c.legacy) return !c.unit && !c.signer && !c.signedWeek && !c.deliverWeek && c.delivered &&
        !c.resourceUnit && !c.reserved && !c.advance && !c.cost && !c.managerSigned;
    return c.unit>0 && c.resourceUnit>0 && (c.signer==c.unit || c.signer==1) &&
           c.signedWeek>=1 && c.signedWeek<=maxWeek && c.deliverWeek==c.signedWeek+c.terms.delivery &&
           c.due>=c.deliverWeek && c.due<=c.deliverWeek+4 && c.advance==c.total*c.terms.advance/100 &&
           (!c.reserved || c.reserved==c.terms.units*(c.rush?2:1));
}
bool validRecord(const Ledger& e) {
    return e.week>=1 && e.week<=maxWeek && e.unit>0 && e.other>=0 && e.contract>=0 && e.payable>=0 &&
           !e.kind.empty() && e.kind.size()<=64 && bounded(e.amount,2*maxCash);
}
bool validRecord(const Audit& a) {
    return a.week>=1 && a.week<=maxWeek && a.unit>0 && a.contract>=0 &&
           a.actor.size()<=128 && a.action.size()<=128 && a.status.size()<=128 &&
           a.reason.size()<=4096 && a.alternative.size()<=4096 &&
           bounded(a.actual,128*maxCash) && bounded(a.expected,128*maxCash);
}
bool validRecord(const Report& r) {
    return r.week>=1 && r.week<maxWeek && r.collected>=0 && r.collected<=1024 &&
           bounded(r.open,64*maxCash) && bounded(r.close,64*maxCash) &&
           r.receipts>=0 && r.receipts<=64*maxCash && r.expenses>=0 && r.expenses<=64*maxCash &&
           r.interest>=0 && r.interest<=64*maxCash && r.payablesPaid>=0 && r.payablesPaid<=64*maxCash;
}
bool valid(const State& s) {
    if(s.week<1 || s.week>maxWeek || s.historyStart<1 || s.historyStart>s.week ||
       s.nextCompany<2 || s.nextCompany>1000000000 || s.nextContract<1 || s.nextContract>1000000000 ||
       s.revision<0 || s.revision>9000000000000000000LL || s.completed<0 || s.completed>500000000 ||
       !bounded(s.weekOpening,64*maxCash) || s.ledgerBase<0 || s.auditBase<0 || s.reportBase<0 ||
       s.ledgerBase>9000000000000000LL || s.auditBase>9000000000000000LL ||
       s.reportBase>9000000000000000LL ||
       s.companies.empty() || s.companies.size()>64 || s.holdings.size()+1!=s.companies.size() ||
       s.contracts.size()>1024 || s.lastClosed.size()>1024 || s.audit.size()>2048 || s.ledger.size()>4096 || s.reports.size()>104 ||
       s.market < -1 || s.market>1 || (s.mode!=sim::Mode::Developer && s.market!=0)) return false;
    if(s.mode==sim::Mode::Challenge) {
        if(s.week>27 || (!s.ended && s.week>26) || (s.won && (!s.ended || s.week!=27))) return false;
    } else if((s.mode!=sim::Mode::Developer && s.mode!=sim::Mode::Sandbox) ||
              s.week<27 || s.ended || !s.won) return false;
    std::set<int> ids,stakes,contracts;
    for(const auto& c:s.companies) {
        if(c.id<1 || c.id>=s.nextCompany || !ids.insert(c.id).second || !known(c.sector) || !validCompanyName(c.name) ||
           !bounded(c.cash) || c.debt<0 || c.debt>maxCash || c.stock<0 || c.stock>1000000 ||
           c.weeklyBudget < -1 || c.weeklyBudget>maxCash || c.spent<0 || c.spent>maxCash ||
           (c.weeklyBudget!=-1 && c.spent>c.weeklyBudget) ||
           c.capacity<1 || c.capacity>1000000 || c.used<0 || c.used>c.capacity ||
           !goodPolicy(c.policy) || (c.approved && c.dismissed)) return false;
        if(c.org!=Org::Independent && c.org!=Org::Pool && c.org!=Org::Division) return false;
        if(c.org!=Org::Independent && stake(s,c.id)!=100) return false;
        if(c.org==Org::Division && (c.id==1 || c.cash || c.debt)) return false;
    }
    if(!ids.count(1)) return false;
    for(const auto& h:s.holdings)
        if(!ids.count(h.unit) || h.unit==1 || !stakes.insert(h.unit).second || h.percent<1 ||
           h.percent>100) return false;
    std::set<std::pair<int,int>> signings;
    auto validContract=[&](const Contract& c) {
        if(!validRecord(c) || c.id>=s.nextContract || !contracts.insert(c.id).second ||
           c.due<s.historyStart || c.due>s.week+16 || !validSigner(s,c)) return false;
        if(c.legacy) return true;
        const auto* unit=find(s,c.unit);
        const auto* source=find(s,c.resourceUnit);
        if(!unit || !source || stake(s,c.unit)<=50 || c.signedWeek<s.historyStart ||
           c.signedWeek>s.week || !signings.emplace(c.signedWeek,c.unit).second ||
           (c.signedWeek==s.week && !unit->ordered) ||
           c.delivered!=(c.deliverWeek<s.week) ||
           c.due!=c.deliverWeek+sim::industryProfile(unit->sector).lag+(c.rush?1:0)) return false;
        // The original supplier can leave the pool after signing, but the
        // reservation and the kind of resource must still match the contract.
        const auto type=resourceType(unit->sector);
        return resourceType(source->sector)==type &&
               c.reserved==(type==Resource::Stock?0:c.terms.units*(c.rush?2:1));
    };
    for(const auto& c:s.contracts) if(c.due<s.week || !validContract(c)) return false;
    for(const auto& c:s.lastClosed) if(c.due!=s.week-1 || !c.delivered || !validContract(c)) return false;
    for(const auto& u:s.companies) {
        int active=0;
        for(const auto& x:s.contracts) if(!x.delivered && x.resourceUnit==u.id) active+=x.reserved;
        if(u.used!=active) return false;
    }
    for(const auto& e:s.ledger)
        if(!validRecord(e) || e.week<s.historyStart || e.week>s.week || !ids.count(e.unit) ||
           (e.other && !ids.count(e.other)) || e.contract>=s.nextContract || e.payable>=s.nextPayable) return false;
    for(const auto& a:s.audit)
        if(!validRecord(a) || a.week<s.historyStart || a.week>s.week || !ids.count(a.unit) ||
           a.contract>=s.nextContract) return false;
    const Report* last=nullptr;
    for(const auto& r:s.reports) {
        if(!validRecord(r) || r.week<s.historyStart || r.week>=s.week ||
           (last && (r.week!=last->week+1 || r.open!=last->close))) return false;
        last=&r;
    }
    if(last && (last->week!=s.week-1 || last->close!=s.weekOpening)) return false;
    if(!validPayables(s)) return false;
    if(s.mode==sim::Mode::Challenge) {
        const auto progress=challengeProgress(s);
        if(s.week==progress.deadline+1) return s.won==progress.targetsMet();
        if(s.ended!=(progress.distressedUnit!=0)) return false;
    }
    return true;
}

Quote quote(const State& s,const Command& cmd) {
    Quote q; const auto* c=find(s,cmd.company);
    if(!c || !known(c->sector) || s.week<1 || s.week>maxWeek || s.market < -1 || s.market>1)
        {q.reason="未知业务或无效经营周期"; return q;}
    const auto p=sim::industryProfile(c->sector);
    const auto& t=cmd.terms; q.resource=resourceType(c->sector);
    q.resourceUnit=cmd.resourceUnit?cmd.resourceUnit:c->id;
    const auto* source=find(s,q.resourceUnit);
    if(!source || !mayShare(s,c->id,source->id) || resourceType(source->sector)!=q.resource) {
        q.reason="借用资源须来自相同资源类型的全资同池公司或同一法人事业部"; return q;
    }
    // A small operator can source one lot on demand. Larger orders require stock on hand.
    q.available=q.resource==Resource::Stock ? source->stock+(source==c?std::max(1,c->capacity-1):0) :
                                           source->capacity-source->used;
    if(!goodTerms(t) || (cmd.arg!="standard" && cmd.arg!="rush")) {
        q.reason="数量 1–10，价格 60–150%，预付 0–80%，交期 0–4 周；单型 standard/rush"; return q;
    }
    const bool rush=cmd.arg=="rush"; q.needed=t.units*(rush?2:1);
    const int cycle[]={100,110,104,94,90,98};
    const int market=cycle[(s.week-1+p.phase)%6]+25*s.market;
    const Money outlay=static_cast<Money>(p.outlay)*t.units*(rush?170:100)/100;
    q.cost=outlay-(q.resource==Resource::Stock ? (p.outlay/4)*std::min(source->stock,q.needed) : 0);
    const Money margin=static_cast<Money>(p.margin)*market*t.units*(rush?140:100)/10000;
    q.gross=(outlay+margin)*t.price/100;
    q.advance=q.gross*t.advance/100;
    q.deliverWeek=s.week+t.delivery; q.due=q.deliverWeek+p.lag+(rush?1:0);
    const int acceptable=110+(rush?3:0)+(t.units>1?2:0)-t.advance/5-t.delivery*3+4*s.market;
    q.maximumPrice=acceptable;
    if(stake(s,c->id)<=50) q.reason="该业务未获多数经营权";
    else if(s.ended) q.reason="挑战已结束";
    else if(q.due>=maxWeek) q.reason="收款周超出可结算范围";
    else if(s.nextContract>=1000000000 || s.contracts.size()>=1024) q.reason="待收合同或编号已达上限";
    else if(usable(s,c->id)<0) q.reason="该经营钱包存在欠款，须先注资或融资";
    else if(c->ordered) q.reason="本周已签约";
    else if(t.price>acceptable) q.reason="客户还价：按当前预付和交期，报价最高为基准的 "+
                                           std::to_string(acceptable)+"%";
    else if(q.needed>q.available) q.reason="业务 #"+std::to_string(source->id)+" 资源可用 "+
        std::to_string(q.available)+"，该单需 "+std::to_string(q.needed);
    else if(!budgetAllows(*c,q.cost)) q.reason="业务周预算不足，已承诺 "+std::to_string(c->spent)+
        " 元，签约还需 "+std::to_string(q.cost)+" 元";
    else if(usable(s,c->id)+q.advance<q.cost) q.reason="可用资金 "+std::to_string(usable(s,c->id))+
        " 元，扣除客户预付后需 "+std::to_string(q.cost-q.advance)+" 元";
    else {q.accepted=true; q.reason="客户接受条款，可以签约";}
    return q;
}

namespace {
bool mutate(State& s,const Command& cmd,std::string& why,bool manager) {
    const auto& v=cmd.verb;
    Company* c=lookup(s,cmd.company);
    if(!c) return refuse(why,"未知公司或事业部");
    if(manager && v!="order" && v!="resource" && v!="borrow")
        return refuse(why,"经理未获此项权限");
    if(v=="sandbox" || v=="developer") {
        if(s.mode!=sim::Mode::Challenge || !s.ended || !s.won)
            return refuse(why,"仅在期限挑战达标后可选择一次");
        s.mode=v=="sandbox"?sim::Mode::Sandbox:sim::Mode::Developer; s.ended=false;
        why="已续玩并保留集团资产和合同"; return true;
    }
    if(s.ended) return refuse(why,"本轮挑战已结束");
    const auto p=sim::industryProfile(c->sector);
    if(v=="expand" || v=="invest" || v=="acquire") {
        if(!known(cmd.arg)) return refuse(why,"请指定行业代码");
        const auto target=sim::industryProfile(cmd.arg);
        if(v=="expand") {
            if(s.companies.size()>=64) return refuse(why,"经营单位数量已达上限");
            const Money cost=baseValue(target);
            if(usable(s,1)<cost) return refuse(why,"总部可用资金不足，自建需 "+std::to_string(cost));
            Company b; b.id=s.nextCompany++; b.sector=cmd.arg; b.stock=4;
            post(s,1,-cost,"establish",0,b.id);
            s.companies.push_back(b); s.holdings.push_back({b.id,100});
            why="已自建全资业务 #"+std::to_string(b.id)+"，支出 "+std::to_string(cost)+" 元";
            return true;
        }
        int targetId=0;
        if(cmd.company!=1) {
            if(c->sector!=cmd.arg || stake(s,c->id)==100) return refuse(why,"目标与行业不符或已全资");
            targetId=c->id;
        } else {
            for(const auto& h:s.holdings) if(h.percent<100 && find(s,h.unit)->sector==cmd.arg)
                { targetId=h.unit; break; }
        }
        const int old=targetId?stake(s,targetId):0;
        const int pct=v=="acquire"?100-old:std::min(100-old,20);
        const Money cost=baseValue(target)*(v=="acquire"?160:100)*pct/10000;
        if(usable(s,1)<cost) return refuse(why,"总部可用资金不足，交易需 "+std::to_string(cost));
        if(!targetId) {
            if(s.companies.size()>=64) return refuse(why,"经营单位数量已达上限");
            Company b; b.id=s.nextCompany++; b.sector=cmd.arg; b.capacity=3; b.stock=4;
            targetId=b.id; s.companies.push_back(b); s.holdings.push_back({b.id,0});
        }
        post(s,1,-cost,"buy_equity",0,targetId);
        for(auto& h:s.holdings) if(h.unit==targetId) h.percent+=pct;
        why="业务 #"+std::to_string(targetId)+" 持股 "+std::to_string(old+pct)+
            "%，支出 "+std::to_string(cost)+" 元"; return true;
    }
    if(v=="market" || v=="grant") {
        if(s.mode!=sim::Mode::Developer) return refuse(why,"仅开发沙盒可用");
        if(v=="market") {
            if(cmd.arg!="low" && cmd.arg!="normal" && cmd.arg!="high")
                return refuse(why,"选择 low、normal 或 high");
            s.market=cmd.arg=="low"?-1:cmd.arg=="high"?1:0;
            why="市场已调整，已签条款保持不变"; return true;
        }
        if(!cmd.amount || !bounded(cmd.amount) || stake(s,c->id)<=50 ||
           (cmd.amount<0 && usable(s,c->id)<-cmd.amount)) return refuse(why,"无效金额或无经营权");
        post(s,c->id,cmd.amount,"developer_capital"); why="开发资金已调整"; return true;
    }
    if(stake(s,c->id)<=50) return refuse(why,"非控股投资无日常经营权，仅接收董事会宣派的持股分红");
    if(v=="rename") {
        if(!validCompanyName(cmd.arg)) return refuse(why,"请使用单行名称，最长 384 个 UTF-8 字节。");
        if(c->name==cmd.arg) return refuse(why,"公司名称没有变化。");
        c->name=cmd.arg;
        why=c->name.empty()?"已恢复默认名称":"已更名为 "+c->name;
        return true;
    }
    if((v=="credit-resource" || v=="resource" || v=="upgrade" || v=="dividend") && usable(s,c->id)<0)
        return refuse(why,"当前钱包存在未弥补的缺口，请先注资或融资");
    if(v=="credit-resource") return buyResourcesOnCredit(s,cmd,why);
    if(v=="budget") {
        if(cmd.amount < -1 || cmd.amount>maxCash || (cmd.amount!=-1 && cmd.amount<c->spent))
            return refuse(why,"预算须不少于已承诺的 "+std::to_string(c->spent)+" 元，或 -1 取消上限");
        c->weeklyBudget=cmd.amount;
        why="已调整本业务每周新增经营支出预算"; return true;
    }
    if(v=="order") {
        if(manager && !c->policy.orders) return refuse(why,"未授权签单");
        const auto q=quote(s,cmd);
        if(!q.accepted) return refuse(why,q.reason);
        Contract x; x.id=s.nextContract++; x.unit=c->id; x.signedWeek=s.week;
        x.signer=account(s,c->id);
        x.deliverWeek=q.deliverWeek; x.due=q.due; x.terms=cmd.terms;
        x.total=q.gross; x.cost=q.cost; x.advance=q.advance;
        x.resourceUnit=q.resourceUnit; x.rush=cmd.arg=="rush"; x.managerSigned=manager;
        Company* supplier=lookup(s,q.resourceUnit);
        if(q.resource==Resource::Stock) supplier->stock-=std::min(supplier->stock,q.needed);
        else {x.reserved=q.needed; supplier->used+=x.reserved;}
        c->ordered=true; c->spent+=q.cost;
        if(x.advance) post(s,c->id,x.advance,"customer_advance",x.id);
        post(s,c->id,-x.cost,"order_cost",x.id);
        s.contracts.push_back(x);
        why="已签合同 #"+std::to_string(x.id)+"，第 "+std::to_string(x.due)+
            " 周收尾款 "+std::to_string(x.total-x.advance)+" 元"; return true;
    }
    if(v=="resource" || v=="upgrade") {
        if(manager && !c->policy.resources) return refuse(why,"未授权补充资源");
        if(cmd.amount<1 || cmd.amount>10000) return refuse(why,"每次可采购 1–10000 单位");
        const bool stock=v=="resource" && resourceType(c->sector)==Resource::Stock;
        const Money cost=cmd.amount*(stock?p.outlay/4:p.overhead);
        if(!budgetAllows(*c,cost)) return refuse(why,"本次新增支出 "+std::to_string(cost)+" 元超出业务周预算");
        if(usable(s,c->id)<cost) return refuse(why,"资金不足，采购需 "+std::to_string(cost));
        int& n=stock?c->stock:c->capacity;
        if(n+cmd.amount>1000000) return refuse(why,"资源容量已达上限");
        n+=static_cast<int>(cmd.amount); c->spent+=cost;
        post(s,c->id,-cost,"resource");
        why="已补充业务资源，支出 "+std::to_string(cost)+" 元"; return true;
    }
    if(v=="borrow" || v=="repay") {
        if(manager && !c->policy.finance) return refuse(why,"未授权融资");
        if(!positive(cmd.amount)) return refuse(why,"金额须为正整数");
        Company* payer=lookup(s,account(s,c->id));
        if(v=="borrow") {
            if(cmd.amount>60000-payer->debt) return refuse(why,"该法人的授信余额不足");
            payer->debt+=cmd.amount; post(s,c->id,cmd.amount,"loan");
        } else {
            if(cmd.amount>payer->debt || cmd.amount>usable(s,c->id))
                return refuse(why,"超过可用现金或未还本金");
            payer->debt-=cmd.amount; post(s,c->id,-cmd.amount,"repayment");
        }
        why="贷款本金余额 "+std::to_string(payer->debt)+" 元"; return true;
    }
    if(v=="policy") {
        if(!goodPolicy(cmd.policy)) return refuse(why,"优先级和产能比例须 0–100，资金约束须非负");
        c->policy=cmd.policy; c->approved=c->dismissed=false;
        why="已更新本业务授权，以新预算重新评估提案"; return true;
    }
    if(v=="takeover") {
        c->policy.orders=c->policy.resources=c->policy.finance=false;
        c->approved=false; c->dismissed=true;
        why="经理未执行事项已停止，已签合同仍须履行"; return true;
    }
    if(v=="approve" || v=="dismiss") {
        const auto signature=planSignature(s,c->id);
        if(signature.empty()) return refuse(why,"没有待处理的本周委托");
        if(v=="approve") {
            c->dismissed=false;
            s.audit.push_back({s.week,c->id,"player","approve","approved","批准本周报价及步骤",signature,0,0});
            c->approved=true; why="已批准，结算时重查报价和预算";
        } else {c->approved=false; c->dismissed=true; why="本周提案已驳回";}
        return true;
    }
    if(v=="pool") {
        if(stake(s,c->id)!=100 || c->org!=Org::Independent)
            return refuse(why,"只有独立全资公司可加入资金池");
        c->org=Org::Pool;
        why="已入池，保留该公司的资金份额和独立业务"; return true;
    }
    if(v=="leave") {
        if(c->org!=Org::Pool || c->cash<0 || c->cash>usable(s,c->id))
            return refuse(why,"不在资金池、内部欠款未清，或资金池无法兑付该份额");
        c->org=Org::Independent; why="已兑付份额并退出资金池"; return true;
    }
    if(v=="merge") {
        if(c->id==1 || stake(s,c->id)!=100 || c->org==Org::Division)
            return refuse(why,"只可并入全资子公司");
        const auto* root=find(s,1);
        if(c->org==Org::Pool && root->org!=Org::Pool &&
           (c->cash<0 || c->cash>usable(s,c->id)))
            return refuse(why,"请先清偿资金池内部往来，再转移余额");
        const Money cash=c->cash, debt=c->debt; const int id=c->id;
        record(s,id,1,0,"merge_transfer",-cash); record(s,1,id,0,"merge_transfer",cash);
        c->cash=c->debt=0; c->org=Org::Division;
        c->approved=false; c->dismissed=true; c->policy=Policy{};
        auto* head=lookup(s,1); head->cash+=cash; head->debt+=debt;
        why="已并为事业部，存量债务及合同回款归总部，原业务编号保留"; return true;
    }
    if(v=="fund" || v=="dividend") {
        if(!positive(cmd.amount) || c->id==1 || c->org==Org::Division)
            return refuse(why,"须指定独立经营的子公司和正金额");
        const int id=c->id;
        if(v=="fund") {
            if(usable(s,1)<cmd.amount) return refuse(why,"总部可拨资金不足");
            post(s,1,-cmd.amount,"fund",0,id); post(s,id,cmd.amount,"fund",0,1);
            why="已从总部拨款至子公司，集团现金总额不变";
        } else {
            if(cmd.amount>c->cash || cmd.amount>usable(s,id)) return refuse(why,"子公司可分配现金不足");
            const Money share=cmd.amount*stake(s,id)/100;
            post(s,id,-cmd.amount,"dividend_declared",0,1);
            post(s,1,share,"dividend_received",0,id);
            why="董事会已宣派，总部按持股分得 "+std::to_string(share)+" 元";
        }
        return true;
    }
    return refuse(why,"未知集团操作");
}
} // namespace

bool managerApply(State& s,const Command& cmd,std::string& why) {
    // The planner operates on its own candidate so a multi-step plan can be discarded.
    return mutate(s,cmd,why,true);
}
bool apply(State& s,const Command& cmd,std::string& why) {
    return prepareAction(s,cmd,s,why);
}
bool prepareAction(const State& s,const Command& cmd,State& next,std::string& why) {
    if(!valid(s)) return refuse(why,"集团状态无效");
    State candidate=s; const Money before=groupCash(s);
    if(!mutate(candidate,cmd,why,false)) return false;
    if(cmd.verb!="approve") {
        log(candidate,cmd.company,cmd.verb,why,groupCash(candidate)-before);
        if(cmd.verb=="order") candidate.audit.back().contract=candidate.contracts.back().id;
    }
    trim(candidate);
    if(!valid(candidate)) return refuse(why,"操作超出可记录的范围");
    next=std::move(candidate); return true;
}

ChallengeProgress challengeProgress(const State& s) {
    ChallengeProgress p;
    p.cash=groupCash(s); p.debt=totalDebt(s); p.completed=s.completed;
    for(const auto& bill:s.payables) if(stake(s,bill.unit)>50) p.unpaidSuppliers+=bill.amount;
    for(const auto& c:s.companies) if(stake(s,c.id)>50 && c.org!=Org::Division && usable(s,c.id)<0) {
        p.distressedUnit=c.id; break;
    }
    return p;
}
bool settle(State& state,std::string& why) {
    return prepareSettlement(state,state,why);
}
bool prepareSettlement(const State& state,State& next,std::string& why) {
    if(!valid(state) || state.ended || state.week>=maxWeek)
        return refuse(why,"无法结算已结束或无效的周");
    State s=state; Report r; r.week=s.week; r.open=s.weekOpening; s.lastClosed.clear();
    runManagers(s);
    for(auto& x:s.contracts) {
        const int unit=x.legacy?1:x.unit;
        if(!x.delivered && x.deliverWeek<=s.week) {
            if(x.reserved) lookup(s,x.resourceUnit)->used-=x.reserved;
            x.delivered=true; record(s,unit,0,x.id,"delivered",0);
        }
        if(x.due!=s.week) continue;
        const Money finalPayment=x.total-x.advance;
        post(s,unit,finalPayment,"receivable",x.id);
        if(x.managerSigned) s.audit.push_back({s.week,unit,"manager","receivable","collected",
            "已签合同尾款按期到账，过去的签约责任不因接管或并入而消失","",
            x.total-x.advance,finalPayment,x.id});
        s.lastClosed.push_back(x);
        ++r.collected; r.receipts+=finalPayment;
    }
    s.contracts.erase(std::remove_if(s.contracts.begin(),s.contracts.end(),
        [&](const Contract& x){return x.due==s.week;}),s.contracts.end());
    settlePayables(s,r,[](State& st,const Payable& bill) {
        post(st,bill.unit,-bill.amount,"supplier_payment");
        st.ledger.back().payable=bill.id;
    });
    for(auto& c:s.companies) {
        const auto p=sim::industryProfile(c.sector);
        const int owned=stake(s,c.id);
        if(owned>50) {
            // Every productive unit incurs overhead, including a merged division.
            const Money overhead=p.overhead+static_cast<Money>(std::max(0,c.capacity-2))*p.overhead/4;
            post(s,c.id,-overhead,"overhead");
            r.expenses+=overhead;
            // Only legal companies own debt. A merger transfers principal to the parent.
            if(c.debt) {
                const Money fee=moneyDue(c.debt);
                post(s,c.id,-fee,"interest"); r.interest+=fee;
            }
        } else {
            // Outside management runs this company. Only declared distributions are group income.
            const Money profit=static_cast<Money>(p.margin-p.overhead)*(100+25*s.market)/400;
            post(s,c.id,profit,"outside_operating_profit");
            if(s.week%4==0 && c.cash>=10) {
                const Money declared=c.cash/2, received=declared*owned/100;
                post(s,c.id,-declared,"outside_dividend_declared",0,1);
                post(s,1,received,"dividend_received",0,c.id);
            }
        }
        c.ordered=c.approved=c.dismissed=false;
        c.spent=0;
    }
    r.close=groupCash(s); s.weekOpening=r.close;
    s.completed+=r.collected; s.reports.push_back(r); ++s.week;
    why="第 "+std::to_string(r.week)+" 周收回 "+std::to_string(r.collected)+" 单尾款 "+
        std::to_string(r.receipts)+" 元，期末集团现金 "+std::to_string(r.close)+" 元";
    const auto challenge=challengeProgress(s);
    const int unpaid=challenge.distressedUnit;
    if(s.mode==sim::Mode::Challenge) {
        if(unpaid || r.week==challenge.deadline) {
            s.ended=true;
            s.won=r.week==challenge.deadline && challenge.targetsMet();
            why+=s.won?"，挑战达标，可选择一种续玩模式":
                 (unpaid?"，业务 #"+std::to_string(unpaid)+" 的钱包无力结清本周账款，挑战提前结束":
                  "，期限届满，未满足全部目标");
        }
    } else if(unpaid) why+="，业务 #"+std::to_string(unpaid)+" 的钱包出现缺口，请先注资或融资";
    trim(s);
    if(!valid(s)) return refuse(why,"周结算超出可记录的范围，原状态保留");
    next=std::move(s); return true;
}
} // namespace group
