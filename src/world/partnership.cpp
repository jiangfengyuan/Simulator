#include "engine.hpp"

namespace world { namespace engine {
namespace {
// Foreign distributions are claims on the foreign business. They are not
// unrestricted cash at the parent. Keep both the original currency and basis.
void reserve(World& w,int cityId,int kind,Amount value,int counterpart,const std::string& memo) {
    if(value<=0) return;
    const auto scale=currency(cityId,w.now).scale;
    const auto local=foreignAmount(w,cityId,value);
    auto it=std::find_if(w.earnings.begin(),w.earnings.end(),[&](const Earnings& e) {
        return e.city==cityId && e.kind==kind && e.scale==scale;
    });
    if(it==w.earnings.end()) {
        require(w.earnings.size()<1024,"境外收益明细已满，请先办理汇回或再投资");
        w.earnings.push_back({cityId,kind,0,0,scale});
        it=w.earnings.end()-1;
    }
    require(local>=0 && local<=MaxAmount-it->local && value<=MaxAmount-it->due,
            "境外收益折算超过账本范围");
    pay(w,0,0,Receivables,counterpart,value,memo);
    it->due+=value;it->local+=local;
}
std::string settle(World& w,const Command& c) {
    require(c.target>0 && c.target<=int(w.earnings.size()),"请选择待处置收益编号");
    const auto& claim=w.earnings[c.target-1];
    const bool reinvest=c.op==Op::Reinvest;
    const auto face=claim.due;
    require(face>0,"这笔收益已经处理");
    need(expansionBlock(w,claim.city,claim.kind,c.op));
    Unit* target=nullptr;
    if(reinvest) {
        for(auto& u:w.sites) if(u.city==claim.city && u.kind==claim.kind &&
                trading(u) && u.stopUntil<=w.now && operationBlock(w,u).empty()) {
            target=&u;break;
        }
        require(target && target->equipment<32,"须有同城同业、可增配设备的在营网点");
        require(w.now>=w.restrictedUntil,"重组限制期内暂缓再投资");
    }
    const Amount local=ratio(claim.local,currency(claim.city,w.now).scale,claim.scale);
    const Amount proceeds=std::max<Amount>(0,baseAmount(w,claim.city,local));
    const int debit=reinvest?Equipment:Cash;
    const int unitId=target?target->id:0;
    pay(w,unitId,0,debit,Receivables,std::min(face,proceeds),reinvest?"当地收益转设备":"审核后汇回境外收益");
    if(proceeds>face) pay(w,unitId,0,debit,FxDifference,proceeds-face,"收益换算差额");
    if(proceeds<face) pay(w,unitId,0,FxDifference,Receivables,face-proceeds,"收益换算差额");
    if(target) {
        const auto m=localMarket(w,*target);
        require(proceeds>=(m.rent+m.wage)*2,"收益不足以添置一套设备，可保留至下次分配");
        ++target->equipment;
        target->assetValue+=proceeds;
    } else {
        const Amount fee=ratio(proceeds,75,10000);
        pay(w,0,0,Funding,Cash,fee,"收益汇回银行费用（模型）");
    }
    const std::string result=std::string(cityName(claim.city,w.now))+(target?" 当地增配设备 ":" 收益汇回，费用前 ")+
                             cash(w,proceeds)+"，按办理时汇价结转，无重复收入。";
    w.earnings.erase(w.earnings.begin()+c.target-1);
    return result;
}
void cost(World& w,Venture& v) {
    auto& b=v.book;
    const auto local=market(v.city,w.now,v.kind,pathAt(w,v.city));
    const auto overhead=std::max<Amount>(1,baseAmount(w,v.city,local.wage+local.rent)*20);
    const auto spent=std::min(b.cash(),overhead);
    if(!spent) return;
    // Generated operating accounts, not historical company returns. The
    // partner runs production. No group site, licence or controlled rival.
    const auto noise=int(mix(w.spec.seed,unsigned(v.city*31+v.kind),unsigned(w.now/Day))%25)-12;
    const auto factor=bounded(99+(local.reach-80)/4+local.cluster/3+
                              bounded(local.econ.growth/100,-16,12)+noise,60,145);
    const auto receipt=ratio(spent,factor,100);
    b.post(Operations,Cash,spent);
    b.post(Cash,Sales,receipt);
    if(receipt<=spent) return;
    const auto tax=ratio(receipt-spent,local.tax,10000);
    b.post(Tax,Cash,tax);
    const auto distribution=(receipt-spent-tax)/2;
    b.post(Capital,Cash,distribution);
    const auto share=ratio(distribution,40,100);
    payDividend(w,v.city,v.kind,share,"合营企业分配利润");
    v.paid+=share;
}
} // namespace
void payDividend(World& w,int cityId,int k,Amount amount,const std::string& memo) {
    if(sameMarket(w.spec.city,cityId,w.now)) pay(w,0,0,Cash,OtherIncome,amount,memo);
    else reserve(w,cityId,k,amount,OtherIncome,memo+"，留存当地待核汇回");
}
void distribute(World& w) {
    // Ring-fence the realized surplus only. Never convert a signed order or
    // a receivable that has not been collected into distributable proceeds.
    for(auto& u:w.sites) {
        if(u.city==w.spec.city || sameMarket(u.city,w.spec.city,w.now)) continue;
        Amount margin=u.sales-u.outlay;
        for(const auto& j:w.jobs) if(j.site==u.id && (j.stage==Stage::Invoiced || j.stage==Stage::Overdue) &&
                                     (j.starter || !financial(j.kind))) margin-=j.gross-j.advance;
        if(margin<=u.threshold) continue;
        const auto tax=localMarket(w,u).tax;
        const auto held=std::min(availableCapital(w),ratio(margin-u.threshold,10000-tax,10000));
        if(held<=0) continue;
        reserve(w,u.city,u.kind,held,Cash,"境外网点已实现税后收益留存，待核汇回或再投资");
        u.threshold=std::min(margin,u.threshold+ratio(held,10000,10000-tax));
    }
}
void ventureMonth(World& w) {
    for(auto& v:w.ventures) {
        if(v.ended || v.ready>w.now) continue;
        auto gate=chronicle::evaluate(w.spec.city,v.city,w.now,v.kind,chronicle::Action::Joint);
        if(gate.status==chronicle::Status::Restricted || gate.status==chronicle::Status::Unsettled) continue;
        cost(w,v);
    }
}
std::string partnership(World& w,const Command& c) {
    if(c.op==Op::Remit || c.op==Op::Reinvest) return settle(w,c);
    if(c.op==Op::Divest) {
        require(c.target>0 && c.target<=int(w.ventures.size()),"请选择合营编号");
        auto& v=w.ventures[c.target-1];
        require(!v.ended,"合营股权已经转让");
        need(expansionBlock(w,v.city,v.kind,c.op));
        const auto proceeds=ratio(std::max<Amount>(0,v.book.equity()),40,100);
        pay(w,0,0,Cash,Investments,std::min(v.cost,proceeds),"当地受让人结清合营权益");
        if(proceeds>v.cost) {
            pay(w,0,0,Cash,OtherIncome,proceeds-v.cost,"合营股权转让收益");
            w.capex+=proceeds-v.cost;
        } else pay(w,0,0,CreditLoss,Investments,v.cost-proceeds,"合营股权转让损失");
        v.ended=w.now;v.cost=0;
        return "已转让合营权益。单独留存的已分配收益仍须另行处理。";
    }
    need(expansionBlock(w,c.target,c.option,Op::Joint));
    require(w.now>=w.restrictedUntil && w.credit>=45 && w.book.equity()>0,"限制期、信用或净资产不允许合营");
    require(w.ventures.size()<128,"合营项目记录已满");
    Venture v;
    v.city=c.target;v.kind=c.option;v.entered=w.now;
    v.ready=w.now+30*Day;
    const auto total=std::max<Amount>(5,entryQuote(w,v.city,v.kind)*2);
    v.cost=ratio(total,40,100);
    require(v.cost<=availableCapital(w),"可用资金不足以认缴四成出资");
    pay(w,0,0,Investments,Cash,v.cost,"新设合营企业，出资四成");
    v.book.post(Cash,Capital,total);
    w.ventures.push_back(v);
    return "新设合营 #"+to_string(w.ventures.size())+" · 本方 40%，当地合作者 60%。筹办 30 天，独立核算，无单方面控制权。";
}
} } // namespace world::engine
