#include "engine.hpp"

#include <cstring>

namespace world {
using namespace engine;
namespace {
using chronicle::Action;
using chronicle::Status;
using chronicle::evaluate;

Action establishment(const Unit& u) {
    return u.entry==Establishment::Acquired?Action::Acquire:
           u.entry==Establishment::Branch?Action::Branch:Action::Local;
}
Action purpose(Op op) {
    switch(op) {
        case Op::Branch: case Op::Relocate: case Op::Reinvest: return Action::Branch;
        case Op::Joint: return Action::Joint;
        case Op::Invest: return Action::Stake;
        case Op::Acquire: return Action::Acquire;
        case Op::Remit: return Action::Remit;
        case Op::Sell: case Op::Divest: return Action::Exit;
        default: return Action::Count;
    }
}
std::string basis(const World& w,const Unit& u,bool requireEvidence) {
    const int source=w.spec.city;
    if(chronicle::reserved(u.city)) return evaluate(source,u.city,w.now,u.kind,establishment(u)).reason();
    auto d=chronicle::historicalDecision(source,u.city,w.now,u.kind,establishment(u));
    if(requireEvidence && !d.allowed()) return d.reason();
    if(d.status==Status::Restricted || d.status==Status::Unsettled) return d.reason();
    if(u.entry!=Establishment::Local && !sameMarket(source,u.city,w.now)) {
        const bool newBorder=sameMarket(source,u.city,u.entered);
        if(newBorder && !d.allowed()) return d.reason();
        d=chronicle::historicalDecision(source,u.city,w.now,u.kind,Action::Funding);
        if(d.status==Status::Restricted || ((requireEvidence || newBorder) && !d.allowed()))
            return d.reason();
    }
    if(highBarrier(u.kind) && (u.licensed || u.mandated)) {
        d=chronicle::historicalDecision(source,u.city,w.now,u.kind,u.licensed?Action::Licence:Action::Mandate);
        if(d.status==Status::Restricted || (requireEvidence && !d.allowed())) return d.reason();
    }
    return {};
}
bool settlement(Op op) {
    switch(op) {
        case Op::Collect: case Op::WriteOff: case Op::Cancel: case Op::Repay:
        case Op::ReturnDeposit: case Op::Restructure: case Op::Sell:
        case Op::Divest: case Op::Remit: case Op::Liquidate: case Op::Acknowledge:
        case Op::Start: case Op::Deliver: case Op::Fix:
            return true;
        default: return false;
    }
}
bool decision(Op op) {return op==Op::Withdraw || op==Op::Relocate || op==Op::Arrange;}
bool relevant(const Unit& u) {
    return u.standing==Standing::Review || u.tradeReview;
}
std::string label(const Unit& u,Tick t) {
    return "网点 #"+to_string(u.id)+" · "+cityName(u.city,t)+" · ";
}
} // namespace

const Unit& mainSite(const World& w) {return w.sites.at(w.primary-1);}
const Path& pathAt(const World& w,int id) {
    if(id==w.spec.city) return w.path;
    for(const auto& region:w.otherPaths) if(region.city==id) return region.path;
    static const Path none{};
    return none;
}
const char* standingName(Standing status) {
    switch(status) {
        case Standing::Operating: return "经营中";
        case Standing::Review: return "暂停待处置";
        case Standing::WindDown: return "退出清理";
        case Standing::Arrangement: return "按当时安排封存";
    }
    return "未知状态";
}
bool trading(const Unit& u) {return u.standing==Standing::Operating;}
bool pendingDecision(const World& w) {
    return !w.bankrupt && std::any_of(w.sites.begin(),w.sites.end(),relevant);
}
bool closingOnly(const World& w) {
    return !w.bankrupt && !pendingDecision(w) && std::none_of(w.sites.begin(),w.sites.end(),trading);
}
bool canArrange(const World& w,const Unit& u) {
    if(u.standing!=Standing::Review || std::strcmp(city(u.city).iso,"CN")!=0) return false;
    const std::string id=evaluate(u.city,u.city,w.now,u.kind,Action::Local).id;
    return id=="cn-plan" || id.find("cn-conversion-")==0 || id.find("cn-merge-")==0;
}
std::vector<std::string> arrangementStatement(const World& w,const Unit& u) {
    if(u.standing!=Standing::Arrangement && !canArrange(w,u)) return {};
    // Reconcile the same open items as validate.cpp, restricted to this site.
    // Group cash, shared loans, and third-party principals cannot be attributed
    // to its private share. No posting is justified by this estimate.
    Amount work=0,due=0,advance=0,debt=0;
    for(const auto& j:w.jobs) if(j.site==u.id) {
        if(j.stage==Stage::Working || j.stage==Stage::Transit || j.stage==Stage::Inbound ||
           j.stage==Stage::Ready || j.stage==Stage::Review) work+=j.cost;
        if(j.stage==Stage::Invoiced || j.stage==Stage::Overdue) {
            if(j.starter || !financial(j.kind)) due+=j.gross-j.advance;
        } else if(j.stage!=Stage::Active && j.stage!=Stage::Completed) advance+=j.advance;
    }
    for(const auto& b:w.bills) if(b.site==u.id) debt+=b.amount;
    const Amount net=u.assetValue+u.stockCost+work+due-advance-debt;
    std::vector<std::string> sheet={
        "交接清单　网点 #"+to_string(u.id)+"，"+stamp(u.changed,false)+" 暂停，按当前未结余额列示",
        "经营资产　设备净额 "+cash(w,u.assetValue)+"，库存 "+cash(w,u.stockCost)+"，在制及在途 "+cash(w,work),
        "往来核对　应收 "+cash(w,due)+"，预收 "+cash(w,advance)+"，应付货款 "+cash(w,debt),
        "本店净额　"+cash(w,net)+"。集团现金、借款与受托资金另列。此数只供核对，未确认私股或收益。"
    };
    if(u.city==422 && u.kind==Retail && u.changed>=at(1956,1,24)) {
        sheet.emplace_back("杂货业交接　转合作商店，单独登记本店往来，不按合营私股计算定息。[YC56]");
        return sheet;
    }
    bool valuation=false,small=false,typical=false,ended=false;
    for(auto* change:chronicle::timeline(u.city,w.now,u.kind,false)) {
        const std::string id=change->id;
        valuation|=id=="cn-valuation";
        small|=id=="cn-small-trade";
        typical|=id=="cn-typical-rate";
        ended|=id=="cn-interest-end";
    }
    if(!valuation) {
        sheet.emplace_back("待清点　原合同可继续处理。具体交接与作价须另核，不预付补偿。");
        return sheet;
    }
    sheet.emplace_back("核资条件　保留交接中的原合同。设备按成新程度、商品按批价等另估，家庭自用财产分列。[PPC56,VALUE56]");
    if(small) sheet.emplace_back("商户分流　小商店也可能转合作或代销，须核准为合营定息户才适用下列办法。[SMALL56]");
    if(ended) sheet.emplace_back("定息停发　按已知月份停止列示私股年息，旧账继续核对。[END66]");
    else if(net<=0 || u.entry!=Establishment::Local || financial(u.kind))
        sheet.emplace_back("暂不试算　需有可核定的本地私股。未自动抵销负债或确认补偿。[RATE56]");
    else {
        // Report an explicitly hypothetical annual amount in functional units.
        // Once approved rates are published we can illustrate a typical case.
        const std::string example="条件试算　仅假设本店净额全部核准为私股，";
        if(typical) sheet.push_back(example+"按通行年息 5% 计 "+cash(w,ratio(net,5,100))+
            "，个别另核。未入账。[INT56]");
        else sheet.push_back(example+"按通常年息 1% 至 6% 计 "+cash(w,ratio(net,1,100))+
            " 至 "+cash(w,ratio(net,6,100))+"，特殊情形另批。未入账。[RATE56]");
    }
    return sheet;
}
std::string decisionMessage(const World& w) {
    if(w.bankrupt) return {};
    for(const auto& u:w.sites) if(relevant(u)) {
        if(u.tradeReview) return label(u,w.now)+u.ruling+" 可解除或更换伙伴，原合同继续记账。";
        return label(u,w.now)+u.ruling+" 暂停新业务。请选择退出清理、转往有准入的市场"+
            (canArrange(w,u)?"或按当时安排封存。":"。");
    }
    if(closingOnly(w)) return "已停止独立经营。仅能清理原有合同和债权债务、查看账册或另选开局。";
    return {};
}
OperatingLimits operatingLimits(const World& w,const Unit& u) {
    OperatingLimits limits;
    if(u.entry!=Establishment::Local) return limits;
    const std::string rule=evaluate(u.city,u.city,w.now,u.kind,Action::Local).id;
    const bool individual=rule=="cn-individual" || rule=="cn-gz-resume";
    if(rule=="cd-patente") limits.maxStaff=1;
    else if(individual || (rule=="cn-1987" && w.now<at(2000))) limits.maxStaff=3;
    if(limits.ownerOnly() || individual || rule=="cu-family" ||
       (rule=="cn-1987" && w.now<at(1994,7,1))) limits.shares=false;
    return limits;
}
bool canIssueShares(const World& w,const Unit& u) {
    // A sale dilutes the entire business, even when requested through a branch.
    return operatingLimits(w,u).shares && (u.id==w.primary || operatingLimits(w,mainSite(w)).shares);
}
std::string operationBlock(const World& w,const Unit& u) {
    if(!trading(u)) return std::string(standingName(u.standing))+" · "+u.ruling;
    if(u.tradeReview) return u.ruling;
    const auto blocked=basis(w,u,false);
    if(!blocked.empty()) return blocked;
    if(u.partner) return tradeStatus(u.city,u.partner,w.now,u.kind);
    return {};
}

std::string contractBlock(const World& w,const Job& j) {
    if(!j.partner || j.stage==Stage::Completed) return {};
    const auto* u=site(w,j.site);
    if(!u || j.partner<1 || j.partner>CityCount) return "原交易地点待核";
    if(sameMarket(u->city,j.partner,w.now)) return {};
    // Stock received and sold locally is not a second export. An inbound
    // transfer, including internal stock, follows supplier -> receiving unit.
    if(j.stage==Stage::Inbound)
        return chronicle::denial(chronicle::historicalDecision(j.partner,u->city,w.now,j.kind,Action::Goods));
    if(j.kind==Retail) return {};
    // In transit the remaining event is clearance. Invoiced sales already
    // passed customs but still require an authorized payment channel.
    if(j.stage==Stage::Transit)
        return chronicle::denial(chronicle::historicalDecision(u->city,j.partner,w.now,j.kind,
                                         shipment(j.kind)?Action::Goods:Action::Services));
    if(j.stage==Stage::Invoiced || j.stage==Stage::Overdue)
        return chronicle::denial(chronicle::historicalDecision(u->city,j.partner,w.now,j.kind,Action::Fx));
    return chronicle::denial(chronicle::historicalTrade(u->city,j.partner,w.now,j.kind));
}
std::string billBlock(const World& w,const Bill& b) {
    const auto* supplier=firm(w,b.supplier);
    const auto* receiver=site(w,b.site);
    if(!supplier || !receiver || supplier->city<1 || supplier->city>CityCount ||
       sameMarket(supplier->city,receiver->city,w.now)) return {};
    return chronicle::denial(chronicle::historicalDecision(supplier->city,receiver->city,w.now,receiver->kind,Action::Fx));
}

std::string expansionBlock(const World& w,int id,int k,Op op) {
    const auto a=purpose(op);
    const int origin=w.spec.city; // capital origin, never the selected branch or its supplier
    const auto right=(a==Action::Remit || a==Action::Exit)?
        chronicle::historicalDecision(origin,id,w.now,k,a):evaluate(origin,id,w.now,k,a);
    if(!right.allowed()) return right.reason();
    if(a==Action::Remit || a==Action::Exit) return {};
    if(!sameMarket(origin,id,w.now)) {
        auto transfer=evaluate(origin,id,w.now,k,Action::Funding);
        if(!transfer.allowed()) return transfer.reason();
    }
    if(std::strcmp(right.id,"hm-cepa")==0) {
        bool proof=false;
        for(const auto& u:w.sites) {
            if(!trading(u) || u.city!=origin || u.kind!=k || !u.entered || !u.delivered) continue;
            const auto d=date(u.entered);
            const auto then=at(d.year+3,d.month,d.month==2 && d.day==29?28:d.day,d.hour,d.minute);
            // The game uses a registered site, local staff and trading record
            // as a proxy for the certificate dossier. It grants no passport exception.
            if(w.now>=then && u.staff>=2 && u.sales>0) proof=true;
        }
        if(!proof) return "CEPA 过渡期须核验同类实质经营满三年、人员、场所、纳税及证明书。模拟要求来源地同业有雇员和已交付业务。[CEPAHK,CEPAMO,MODISTR]";
    }
    return {};
}
std::vector<std::string> businessHistory(const World& w,int id,int k) {
    auto lines=chronicle::dossier(id,w.now,k);
    const auto base=market(id,w.now,k);
    const auto actual=market(id,w.now,k,pathAt(w,id));
    lines.push_back("历史基准与本局 · "+std::string(cityName(id,w.now))+" · "+route(k).business);
    lines.push_back("贷款 "+pct(base.econ.lending)+" → "+pct(actual.econ.lending)+
                    "　增长 "+pct(base.econ.growth)+" → "+pct(actual.econ.growth));
    lines.push_back("客流指数 "+to_string(base.reach)+" → "+to_string(actual.reach)+
                    "　结算汇价 "+number(base.econ.spot,6)+" → "+number(actual.econ.spot,6));
    lines.push_back("原始资金来源 "+std::string(cityName(w.spec.city,at(w.spec.year)))+
                    "　现主要网点 #"+to_string(w.primary)+" · "+cityName(mainSite(w).city,w.now));
    for(const auto& u:w.sites) if(u.city==id) {
        lines.push_back(label(u,w.now)+standingName(u.standing)+(u.ruling.empty()?"":"　"+u.ruling));
        auto sheet=arrangementStatement(w,u);
        lines.insert(lines.end(),sheet.begin(),sheet.end());
    }
    for(auto it=w.branches.rbegin();it!=w.branches.rend();++it)
        lines.push_back("本局记录 "+stamp(it->time,false)+"　"+it->note);
    return lines;
}

namespace engine {
Path& localPath(World& w,int id) {
    if(id==w.spec.city) return w.path;
    for(auto& p:w.otherPaths) if(p.city==id) return p.path;
    city(id);
    w.otherPaths.push_back({id,{}});
    return w.otherPaths.back().path;
}
void inspectHistory(World& w,bool upgrade) {
    if(w.bankrupt) return;
    for(auto& u:w.sites) {
        if(!trading(u)) continue;
        if(!upgrade) for(auto* event:chronicle::changesOn(u.city,w.now,u.kind)) {
            const bool early=event->from>chronicle::dayKey(w.now);
            auto message=label(u,w.now)+(early?"已公布 · "+chronicle::civil(event->from)+" 生效 · ":"生效 · ")+
                         event->fact+" ["+event->sources+"]";
            if(!early) message+=" "+std::string(event->effect);
            note(w,message);
        }
        const auto problem=basis(w,u,upgrade);
        if(!problem.empty()) {
            u.standing=Standing::Review;
            u.tradeReview=false;
            u.ruling=problem;
        } else if(u.partner) {
            auto trade=tradeStatus(u.city,u.partner,w.now,u.kind);
            if(!trade.empty()) {u.tradeReview=true;u.ruling=trade;}
        }
        if(relevant(u)) {
            u.authorized=0;
            u.changed=w.now;
            note(w,label(u,w.now)+u.ruling);
        }
    }
    if(pendingDecision(w)) notice(w,decisionMessage(w));
}
void checkAction(const World& w,const Command& c,const Unit& u) {
    if(w.bankrupt) return;
    if(decision(c.op)) {
        require(u.standing==Standing::Review || (trading(u) && c.op==Op::Withdraw),
                "请选择需要处置的经营网点");
        return;
    }
    if(c.op==Op::Partner && u.tradeReview) return;
    if(pendingDecision(w)) throw std::invalid_argument(decisionMessage(w));
    if(c.op==Op::Start || c.op==Op::Fix || c.op==Op::Deliver ||
       c.op==Op::Collect || c.op==Op::Extend)
        if(auto* existing=job(w,c.target)) need(contractBlock(w,*existing));
    if(!trading(u)) {
        require(settlement(c.op),"已停止新经营，仅允许处理原合同与账款。");
        if(c.op==Op::Start || c.op==Op::Fix || c.op==Op::Deliver) {
            auto* existing=job(w,c.target);
            require(existing && existing->site==u.id && existing->signedAt<=u.changed,
                    "只能处理处置日前的原合同");
        }
        return;
    }
    if(!settlement(c.op) && c.op!=Op::Partner) need(operationBlock(w,u));
    if(c.op==Op::Investor)
        require(canIssueShares(w,u),"当前经营形式不支持出让股权。可先回款或查看经营借款。");
    if(c.op==Op::Hire || c.op==Op::Equipment || (c.op==Op::Delegate && c.value)) {
        const auto limits=operatingLimits(w,u);
        require(!limits.ownerOnly(),"小商贩执照属于本人，业主须亲自摆摊，不可招聘、授权或扩建。[CD79]");
        if(c.op==Op::Hire)
            require(u.staff<limits.maxStaff,limits.maxStaff==3?
                    "此处按业主和至多两名帮手模拟，不将学徒视作正式雇员。[CN81,CN87]":"单个网点已达到 40 人");
    }
}
std::string respond(World& w,const Command& c) {
    const int old=c.site;
    auto& original=unit(w,old);
    const auto place=original.city;
    const auto kind=original.kind;
    if(c.op==Op::Arrange) require(canArrange(w,original),"未核实适用于当时当地的历史处置安排");
    if(c.op==Op::Withdraw && trading(original) && !sameMarket(w.spec.city,place,w.now))
        need(expansionBlock(w,place,kind,Op::Sell));
    int next=0;
    if(c.op==Op::Relocate) {
        require(c.target!=place && c.target>=1 && c.target<=CityCount,"请指定另一处市场");
        for(const auto& dest:w.sites)
            if(trading(dest) && dest.city==c.target && dest.kind==kind && dest.stopUntil<=w.now &&
               operationBlock(w,dest).empty()) {next=dest.id;break;}
        if(!next) {
            need(expansionBlock(w,c.target,kind,Op::Relocate));
            Command establish=c;establish.op=Op::Branch;establish.option=kind;
            corporate(w,establish);
            next=w.sites.back().id;
        }
    }
    // Stable site IDs keep inventory, outstanding invoices and jobs on the
    // old books. Moving management never transfers a licence or any stock.
    auto& u=unit(w,old);
    if(trading(u)) u.ruling="主动退出，资产及未了合同留在原账";
    u.standing=c.op==Op::Arrange?Standing::Arrangement:Standing::WindDown;
    u.tradeReview=false;u.authorized=0;u.changed=w.now;
    auto& p=localPath(w,place);
    p.jobs=std::max(0,p.jobs-u.staff);
    std::string message=label(u,w.now)+standingName(u.standing);
    if(next) {
        if(w.primary==old) w.primary=next;
        message+="，后续经营转至 #"+to_string(next)+" "+cityName(c.target,w.now);
    }
    message+="。原合同、库存、设备及债务留在原账，不再接单。";
    if(u.standing==Standing::Arrangement) message+="历史档案可查本店交接清单。";
    append(w.branches,Event{w.now,message},64);
    clearAttention(w,0);
    if(pendingDecision(w)) notice(w,decisionMessage(w));
    return message;
}
} // namespace engine
} // namespace world
