#include "engine.hpp"

namespace world {
using namespace engine;
std::string stageName(Stage s) {
    switch(s) {
        case Stage::Accepted: return "待开工";
        case Stage::Working: return "进行中";
        case Stage::Ready: return "待交付";
        case Stage::Review: return "待补救";
        case Stage::Transit: return "待客户签收";
        case Stage::Invoiced: return "待收款";
        case Stage::Overdue: return "已逾期";
        case Stage::Active: return "持续服务";
        case Stage::Inbound: return "采购在途";
        case Stage::Completed: return "已结清";
    }
    return "状态未知";
}
std::vector<const Job*> workQueue(const World& w,int id,int pinned,std::size_t limit) {
    std::vector<const Job*> list;
    for(const auto& j:w.jobs) if(j.site==id) list.push_back(&j);
    auto urgent=[pinned](const Job* p,const Job* q) {
        if((p->id==pinned)!=(q->id==pinned)) return p->id==pinned;
        auto rank=[](Stage s) {
            return s==Stage::Review || s==Stage::Overdue?0:s==Stage::Ready?1:s==Stage::Accepted?2:3;
        };
        const int i=rank(p->stage),j=rank(q->stage);
        if(i!=j) return i<j;
        if(i<3 && p->deadline!=q->deadline) return p->deadline && (!q->deadline || p->deadline<q->deadline);
        return p->due!=q->due?p->due<q->due:p->id<q->id;
    };
    if(limit && list.size()>limit) {
        std::partial_sort(list.begin(),list.begin()+limit,list.end(),urgent);
        list.resize(limit);
    } else std::sort(list.begin(),list.end(),urgent);
    return list;
}
std::string actionName(const World& w,const Job& j) {
    const auto& r=route(j.kind);
    auto* u=site(w,j.site);
    if(j.mandated && j.stage==Stage::Accepted)
        return j.kind==Bank?"核对授信材料":j.kind==Broker?"收集投保资料":"核对受托资料";
    if(j.mandated && j.stage==Stage::Ready)
        return j.kind==Bank?"递交银行复核":j.kind==Broker?"递交持牌经纪机构":"交由管理人建仓";
    switch(j.stage) {
        case Stage::Accepted:
            if(u && stockBased(j.kind)) {
                const int missing=j.units-usableStock(*u,j.legacy?0:j.quality);
                if(missing>0) {
                    if(!j.legacy && u->quality<j.quality)
                        return "切换至"+std::string(gradeName(j.quality))+"品质";
                    return "采购缺少的 "+to_string(missing)+" "+r.unit;
                }
            }
            return j.starter?"开始服务":r.work;
        case Stage::Ready: return j.starter?"提交记录并收款":r.handover;
        case Stage::Review:
            switch(j.kind) {
                case Factory: return "返工并复检";
                case Build: return "追加材料并复核";
                case Research: return "修订方案再试制";
                case Repair: return "免费返修";
                case Software: return "修复后重新测试";
                case Rental: return "修复受损设备";
                default: return "补充处理后复核";
            }
        case Stage::Overdue: return j.kind==Bank?"催收本金":"协商回款";
        case Stage::Active:
            if(j.kind==Bank) return j.mandated?"跟进合作银行回款":"等待还本付息";
            if(j.kind==Fund) return "等待组合估值与收费";
            if(j.kind==Broker) return "等待退保期或续保";
            return "等待续费";
        case Stage::Invoiced: return j.kind==Broker&&!j.starter ? "等待佣金结算":"等待到期回款";
        case Stage::Transit: return "等待客户签收";
        case Stage::Inbound: return "等待采购入库";
        case Stage::Working:
            if(j.mandated) return j.kind==Bank?"等待授信材料核对完成":j.kind==Broker?"等待投保资料收齐":"等待受托资料核对完成";
            return "等待"+std::string(j.starter?"服务完成":r.work);
        case Stage::Completed: return "已结清";
    }
    return {};
}
std::string status(const World& w,const Job& j) {
    const auto* u=site(w,j.site);
    if(!u) return "网点不存在";
    const auto gap=contractBlock(w,j);
    if(!gap.empty()) return "按原合同暂停　"+gap;
    const int have=usableStock(*u,j.legacy?0:j.quality);
    if(j.stage==Stage::Accepted && stockBased(j.kind) && have<j.units)
        return "缺货 "+to_string(j.units-have)+" "+route(j.kind).unit+"，需要"+gradeName(j.quality)+"或更高品质";
    if(j.stage==Stage::Accepted && staffing(w,j.site)>=capacity(*u))
        return "工位已满，先交付在制业务或扩容";
    if(j.stage==Stage::Ready && j.client && firm(w,j.client)->insolvent)
        return "客户停业，取消业务并处置在制品";
    if(j.stage==Stage::Overdue) return "选择催收、展期或核销，先确认损失";
    if(j.stage==Stage::Review) return "补救成本 "+cash(w,std::max<Amount>(1,j.cost/5))+"，或取消业务";
    if(j.stage==Stage::Ready) return "已具备交付条件，"+actionName(w,j);
    if(j.stage==Stage::Accepted) return "资源齐备，可以开始";
    if(j.due>w.now) return actionName(w,j)+" · "+stamp(j.due);
    return stageName(j.stage);
}
std::string describe(const World& w,const Job& j) {
    const auto& r=route(j.kind);
    std::string product=j.stage==Stage::Inbound?"采购":j.starter?r.starter:r.product;
    std::string value=cash(w,j.gross);
    if(j.stage==Stage::Inbound) value=cash(w,j.cost);
    else if(!j.starter && j.kind==Bank) value="本金 "+cash(w,j.principal)+" · 利息 "+value;
    else if(!j.starter && j.kind==Broker) value="保费 "+cash(w,j.principal)+" · 佣金 "+value;
    else if(!j.starter && j.kind==Fund) value="受托 "+cash(w,j.exposure?j.exposure:j.principal)+" · 已收费 "+cash(w,j.received);
    return "#"+to_string(j.id)+" "+product+" × "+to_string(j.units)+" · "+stageName(j.stage)+" · "+
        (j.mandated?"合作方 · "+value+" · 服务费 "+cash(w,j.service):value);
}
Command recommended(const World& w,int id) {
    Command c;c.site=id;c.op=Op::Acknowledge;
    const auto* u=site(w,id);
    if(!u || w.bankrupt || pendingDecision(w)) return c;
    bool inbound=false;
    for(const auto& j:w.jobs) if(j.site==id && j.stage==Stage::Inbound) inbound=true;
    for(auto stage:{Stage::Ready,Stage::Review,Stage::Overdue,Stage::Accepted}) {
        for(const auto& j:w.jobs) if(j.site==id && j.stage==stage) {
            if(!contractBlock(w,j).empty()) continue;
            c.target=j.id;
            if(stage==Stage::Ready) {
                c.op=j.client && firm(w,j.client)->insolvent?Op::Cancel:Op::Deliver;
            } else if(stage==Stage::Review) c.op=Op::Fix;
            else if(stage==Stage::Overdue) c.op=Op::Collect;
            else if(stockBased(j.kind) && usableStock(*u,j.legacy?0:j.quality)<j.units) {
                if(inbound) return c;
                if(!trading(*u)) {c.op=Op::Cancel;return c;}
                if(!j.legacy && j.quality>u->quality) {c.op=Op::Quality;c.value=j.quality;return c;}
                c.op=Op::Buy;c.value=j.units-usableStock(*u,j.legacy?0:j.quality);
                const auto* vendor=firm(w,firmId(j.kind==Retail?partnerId(*u):u->city,0));
                if(vendor && (vendor->insolvent || vendor->lots<c.value)) c.option=1;
            } else if(staffing(w,id)<capacity(*u)) c.op=Op::Start;
            return c;
        }
    }
    // Until the owner has completed the first example, keep the current
    // file in focus even if the team could begin several in parallel.
    if(!u->delivered || (highBarrier(u->kind) && !starting(*u) && !u->specialistDone))
        for(const auto& j:w.jobs) if(j.site==id && j.stage==Stage::Working) return c;
    if(staffing(w,id)>=capacity(*u) || u->stopUntil>w.now) return c;
    const auto q=feasibleOffer(w,id,false);
    if(!viable(w,id,q)) return c;
    if(needsStock(*u) && q.stockNeeded) {
        if(inbound) return c;
        c.op=Op::Buy;
        c.value=(u->kind==Retail && !u->delivered && !u->stock && !u->partner &&
                 stockPrice(w,id)*100+q.bridge<=availableCapital(w))?std::max(100,q.units):q.stockNeeded;
        auto* vendor=firm(w,firmId(u->kind==Retail?partnerId(*u):u->city,0));
        if(vendor && (vendor->insolvent || vendor->lots<c.value)) {
            c.option=1;
            const auto extra=(stockPrice(w,id,true)-stockPrice(w,id))*c.value;
            if(extra>=q.contribution || q.upfront+extra+q.bridge>availableCapital(w)) c.op=Op::Acknowledge;
        }
    } else {c.op=Op::Accept;c.value=q.units;}
    return c;
}
Tick nextDecision(const World& w,int id) {
    const auto* u=site(w,id);
    if(!u) return nextEvent(w);
    if(u->stopUntil>w.now) return u->stopUntil;
    Tick due=0;
    for(const auto& j:w.jobs) if(j.site==id && j.due>w.now &&
        (j.stage==Stage::Working || j.stage==Stage::Inbound || j.stage==Stage::Transit) &&
        (!due || j.due<due)) due=j.due;
    // Day closes still run. Decisions in other branches interrupt the jump.
    return due?due:nextEvent(w);
}
std::string nextStep(const World& w,int id) {
    if(w.bankrupt) return "选择经营路线重新创业";
    if(pendingDecision(w)) return "处理历史限制，时钟已暂停";
    auto c=recommended(w,id);
    const auto* u=site(w,id);
    if(!u) return "选择网点";
    if(!trading(*u) && c.op==Op::Acknowledge) return "仅清理原有业务或切换网点";
    if(c.op==Op::Quality) return "切换至合同要求的"+std::string(gradeName(int(c.value)))+"品质";
    if(c.op==Op::Buy) return std::string(c.option?"备选采购 ":"采购 ")+to_string(c.value)+" "+route(u->kind).unit;
    if(c.op==Op::Accept) {
        if(starting(*u)) return "承接"+productName(*u);
        if(u->kind==Bank) return "受理贷款申请";
        if(u->kind==Broker) return "受理投保咨询";
        if(u->kind==Fund) return "受理资产委托";
        return "确认需求 · "+to_string(c.value)+" "+route(u->kind).unit;
    }
    if(c.op==Op::Cancel) return "取消已停业客户的业务";
    if(c.op!=Op::Acknowledge && c.target) return actionName(w,*job(w,c.target));
    if(u->stopUntil>w.now) return "等待开业 · "+stamp(u->stopUntil);
    const auto due=nextDecision(w,id);
    for(const auto& j:w.jobs) if(j.site==id && j.due==due) return actionName(w,j);
    if(w.now%Day<32 || w.now%Day>=80) return "迎接下一营业日";
    const auto q=quote(w,id);
    if(q.reason.empty() && !viable(w,id,q)) return tradingAdvice(w,id,q);
    return "推进到下一个事件";
}
std::string milestone(const World& w) {
    if(w.bankrupt) return "清算完毕 · 保留经验再创业";
    if(closingOnly(w) || pendingDecision(w)) return decisionMessage(w);
    if(!w.completed) return starting(mainSite(w))?"用服务费养活团队，积累行业信用":"完成第一笔业务";
    if(w.sites.size()>=2) {
        for(const auto& s:w.sites) if(!sameMarket(w.spec.city,s.city,w.now)) return "跨国集团 · 管理多市场风险";
        return "多网点经营 · 开拓境外市场";
    }
    if(starting(mainSite(w))) {
        const auto p=permit(w,w.primary);
        if(p.gap.empty()) return "申请专营资格";
        return p.mandateGap.empty()?"申请与持牌机构合作":p.gap;
    }
    if(highBarrier(mainSite(w).kind) && !mainSite(w).specialistDone)
        return "先亲自办一笔专营业务，再交给团队";
    if(operatingLimits(w,mainSite(w)).ownerOnly()) return "业主亲自经营，按客流调整进货量与售价";
    if(mainSite(w).staff<2) return "招聘同事，分配一线工作";
    if(w.book.equity()<2*w.initial) return "积累净资产，向初始资本的两倍前进";
    return "在目标城市设立第二个网点";
}
std::string message(const World& w) {
    if(pendingDecision(w) || closingOnly(w)) return decisionMessage(w);
    if(!w.attention.empty()) return w.attention;
    if(w.spec.challenge) return challengeStatus(w);
    return milestone(w);
}
} // namespace world
