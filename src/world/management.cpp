#include "engine.hpp"

namespace world {
using namespace engine;
Amount operatingProfit(const World& w) {
    // Capital and borrowing never entered income. Remove dividends, disposal
    // gains and other non-operating income as well, retaining realized losses.
    return w.book.profit()+w.book.get(OtherIncome);
}
Amount overdueBalance(const World& w) {
    Amount value=w.rescueLate?w.rescue:0;
    for(const auto& b:w.bills) if(b.arrears) value+=b.amount;
    return value;
}
Tick liquidationDate(const World& w) {
    if(w.spec.difficulty!=Difficulty::Realistic || w.bankrupt) return 0;
    Tick oldest=w.rescueLate;
    for(const auto& b:w.bills)
        if(b.arrears && (!oldest || b.arrears<oldest)) oldest=b.arrears;
    return oldest?oldest+14*Day:0;
}
Amount freeForGrowth(const World& w) {
    // Refundable deposits cannot bankroll a branch. Cash earmarked for
    // committed work and the next operating week is unavailable for expansion.
    const auto deposits=-w.book.get(Deposits);
    const auto lendingOnly=deposits-deposits/5;
    return std::max<Amount>(0,availableCapital(w)-lendingOnly-outstandingCommitments(w)-cashPlan(w,w.now+7*Day));
}
Amount fundingGap(const World& w,const Quote& q) {
    return std::max<Amount>(0,q.upfront+q.bridge+outstandingCommitments(w)-availableCapital(w));
}
Amount authorizedCommitments(const World& w,int id) {
    return site(w,id)?outstandingCommitments(w,id):0;
}
Review reviewPeriod(const World& w,int days) {
    Review r;
    for(auto it=w.days.rbegin();it!=w.days.rend() && r.days<days;++it) {
        ++r.days;r.completed+=it->completed;r.sales+=it->sales;r.profit+=it->profit;
        r.operating+=it->operating;r.financing+=it->financing;r.investing+=it->investing;
    }
    return r;
}
OutletTotals engine::outletTotals(const Unit& u) {
    OutletTotals v;
    v.sales=u.sales;v.costs=u.outlay;v.receipts=u.receipts;
    v.marketing=u.marketingSpend;v.completed=u.delivered;
    for(const auto& c:u.customers) {
        v.attributed+=c.acquiredSales;v.shipped+=c.sold;v.returning+=c.returning;
    }
    return v;
}
OutletReview reviewOutlet(const Unit& u,int days) {
    OutletReview r;
    if(u.closes.size()<2 || days<1) return r;
    r.days=std::min(days,int(u.closes.size())-1);
    const auto& a=u.closes[u.closes.size()-1-r.days];
    const auto& b=u.closes.back();
    auto& v=r.totals;
    v.sales=b.sales-a.sales;v.costs=b.costs-a.costs;
    v.receipts=b.receipts-a.receipts;v.marketing=b.marketing-a.marketing;
    v.attributed=b.attributed-a.attributed;v.shipped=b.shipped-a.shipped;
    v.returning=b.returning-a.returning;v.completed=b.completed-a.completed;
    return r;
}
std::string reviewAdvice(const World& w,int days) {
    const auto r=reviewPeriod(w,days);
    if(w.bankrupt) return "企业已清算，过往经营记录供重新创业时参考。";
    if(overdueBalance(w)) return "欠款已逾期，先催收并偿还最早的欠款，再考虑扩张。";
    if(!r.days) return "每天 20:00 结账后，可在这里核对利润和现金。";
    if(r.profit>0 && r.operating<0)
        return "本期有利润，经营现金却在减少。检查应收期限和库存，避免同时垫付太多订单。";
    if(r.operating<0 && r.financing>0)
        return "经营仍在消耗现金。融资可以争取时间，先核对每笔贡献能否覆盖日常开支。";
    if(!r.completed && r.profit<0)
        return "期间没有交付。查看在办业务的完工日期、员工授权和下一笔到账时间。";
    const Unit* loss=nullptr;
    Amount worst=0;
    for(const auto& u:w.sites) {
        const auto totals=reviewOutlet(u,days).totals;
        if(totals.sales-totals.costs<worst) {worst=totals.sales-totals.costs;loss=&u;}
    }
    if(loss) return "网点 #"+to_string(loss->id)+" 本期亏损 "+cash(w,-worst)+
        "。在企业集团查看回款和复购，在客户报价比较不同方案。";
    if(sevenDayGap(w)) return "七日内资金可能不足，核对应付日期与在途款项。";
    if(r.profit>0 && r.operating>0)
        return "主营业务带来现金。扩张前再核对新网点的设备投入、开业等待期和当地客源。";
    return "对照收入、经营收付和投资支出。借款或股东入资会增加现金，不计营业收入。";
}
std::string customerReport(const World& w,int id) {
    const auto* u=site(w,id);
    if(!u) return {};
    Amount attributed=0,sold=0,repeat=0;
    for(const auto& c:u->customers) {attributed+=c.acquiredSales;sold+=c.sold;repeat+=c.returning;}
    return "回头客销量占比 "+(sold?pct(int(ratio(repeat,10000,sold))):"暂无成交")+
        "  ·  累计推广 "+cash(w,u->marketingSpend)+"  ·  推广带来回款估算 "+cash(w,attributed);
}
Quote feasibleOffer(const World& w,int id,bool manager) {
    auto full=quote(w,id);
    if(!full.reason.empty() || full.units<2 || full.contribution<=0) return full;
    const auto& u=*site(w,id);
    auto fits=[&](const Quote& q) {
        return manager?delegationBlock(w,u,q).empty():viable(w,id,q);
    };
    if(fits(full)) return full;
    // Only shrink a batch to release working capital. A tighter pricing
    // mandate or a hard purchasing cap still requires explicit approval.
    if(manager && (full.commitment+u.spent+outstandingCommitments(w,id)>u.budget ||
       full.defaultBps>u.riskLimit || full.contribution<ratio(full.mandated?full.service:full.total,u.minMargin,10000))) return full;
    int low=1,high=full.units-1;
    Quote best=full;
    while(low<=high) {
        const int n=(low+high)/2;
        auto trial=quote(w,id,n);
        if(trial.contribution<=0) {low=n+1;continue;}
        if(fits(trial)) {best=trial;low=n+1;}
        else high=n-1;
    }
    if(best.units!=full.units)
        best.feedback="按回款前可用资金，已把本批从 "+to_string(full.units)+" 缩至 "+to_string(best.units)+best.unit;
    return best;
}
Adjustment engine::fasterSettlement(const World& w,const Unit& u,const Quote& q,bool weekly) {
    Adjustment result;
    result.proposal.site=u.id;result.proposal.op=Op::Acknowledge;
    if(!q.term || financial(u.kind) || u.spent || !q.units || !q.reason.empty() ||
       q.used>=q.capacity || overdueBalance(w)) return result;
    Amount loss=0;
    if(weekly) {
        const auto opening=std::max(w.foundedAt,u.entered);
        if(w.now%Day!=32 || (w.now/Day-opening/Day)%7!=0) return result;
        const auto week=reviewOutlet(u,7);
        loss=week.totals.costs-week.totals.sales;
        if(week.days<7 || week.totals.completed<2 || loss<=0) return result;
    }
    // In a losing week, evaluate the full cycle before the cash floor
    // becomes binding. Existing prices and terms remain locked.
    const auto buffer=dailyCost(w)*3;
    for(int i=0;i<3;++i) {
        const auto offer=compareOffer(w,u.id,i);
        const auto& p=offer.quote;
        if(!p.units || p.receipt>=q.receipt || p.term>=q.term || p.defaultBps>q.defaultBps) continue;
        const bool revise=!delegationBlock(w,u,p).empty();
        if(revise) {
            // Asking to change two policies always needs one explicit
            // approval. Never reduce the floor below three operating days.
            if(u.reserve<=buffer) continue;
            Unit trial=u;trial.reserve=buffer;
            if(!delegationBlock(w,trial,p).empty()) continue;
        }
        const auto days=std::max<Tick>(1,(p.ready-w.now+Day-1)/Day);
        if(p.contribution*std::min(p.capacity,p.available/p.units)<days*siteCost(w,u)) continue;
        if(revise) {
            result.proposal.op=Op::PositionWithReserve;
            result.proposal.value=buffer;result.proposal.option=i;
            result.title="转向"+offer.customer+"并调整底线";
            result.reason="账期 "+to_string(q.term)+" → "+to_string(p.term)+" 天，现金底线 "+
                cash(w,u.reserve)+" → "+cash(w,buffer)+"，延迟收款风险上升。";
            continue; // prefer a viable proposal without a policy reduction
        }
        result.proposal.op=Op::Position;result.proposal.value=i;
        result.title="转向"+offer.customer;
        result.reason=(loss?"上周网点亏损 "+cash(w,loss):"预计 "+stamp(p.receipt)+" 回款")+
            "，账期 "+to_string(q.term)+" → "+to_string(p.term)+" 天，每批预计贡献 "+cash(w,p.contribution)+"。";
        break;
    }
    return result;
}
int attentionSite(const World& w) {
    if(w.attention.empty()) return 0;
    if(w.attentionJob) {
        const auto* order=job(w,w.attentionJob);
        return order?order->site:0;
    }
    for(const auto& u:w.sites)
        if(u.notified && w.attention.find(policyNotice(u.id))==0) return u.id;
    return 0;
}
Adjustment adjustment(const World& w,int id) {
    Adjustment result;
    result.proposal.site=id;result.proposal.op=Op::Acknowledge;
    const auto* u=site(w,id);
    if(!u || !u->notified || u->notified/Day!=w.now/Day || !(u->authorized&SalesDesk) ||
        attentionSite(w)!=id ||
        w.attentionJob || overdueBalance(w) || w.bankrupt || pendingDecision(w) || !trading(*u)) return result;
    const auto q=feasibleOffer(w,id,true);
    if(q.used>=q.capacity || !q.available) return result;
    if(delegationBlock(w,*u,q).empty()) return fasterSettlement(w,*u,q,true);
    // Let the owner see a concrete alternative without silently loosening
    // approval criteria. Screening and the actual signature use the same quote.
    if(u->kind==Bank && q.principal && (!q.reason.empty() || q.contribution<=0 ||
       q.defaultBps>u->riskLimit || q.contribution<ratio(q.mandated?q.service:q.total,u->minMargin,10000))) {
        Amount best=0;
        for(int i=0;i<3;++i) {
            const auto plan=compareOffer(w,id,i);
            const auto& p=plan.quote;
            if(!delegationBlock(w,*u,p).empty() || p.contribution<=best || p.defaultBps>q.defaultBps) continue;
            best=p.contribution;
            result.proposal.op=Op::Position;result.proposal.value=i;
            result.title="改用"+plan.customer+"方案";
            result.reason="下一份预计贡献 "+cash(w,best)+"，逾期概率 "+pct(p.defaultBps)+"，只改变未来报价。";
        }
        return result;
    }
    if(!q.reason.empty() || q.contribution<=0 || u->spent || q.defaultBps>u->riskLimit) return result;
    Unit trial=*u;
    const auto day=dailyCost(w);
    const auto left=availableCapital(w)-q.upfront-q.bridge-outstandingCommitments(w);
    if(left<u->reserve) {
        auto alternative=fasterSettlement(w,*u,q,false);
        if(!alternative.title.empty()) return alternative;
    }
    if(left<u->reserve && left>=day && u->reserve>day*3) {
        trial.reserve=std::min(day*3,left);
        if(delegationBlock(w,trial,q).empty()) {
            result.proposal.op=Op::Reserve;result.proposal.value=trial.reserve;
            result.title="复核现金底线";
            result.reason="把底线从 "+cash(w,u->reserve)+" 调至 "+cash(w,trial.reserve)+
                " 可恢复接单。回款延误时可能需要融资。";
        }
    } else if(q.commitment>u->budget && !outstandingCommitments(w,id)) {
        trial.budget=q.commitment;
        if(delegationBlock(w,trial,q).empty()) {
            result.proposal.op=Op::Budget;result.proposal.value=trial.budget;
            result.title="复核单日预算";
            result.reason="一笔业务需 "+cash(w,trial.budget)+"，当前预算 "+cash(w,u->budget)+"，调整后也只够本批。";
        }
    }
    return result;
}
std::vector<Priority> priorities(const World& w,int selected) {
    std::vector<Priority> result;
    if(w.bankrupt) return result;
    auto add=[&](int id,int jobId,const std::string& title,const std::string& detail,Priority::Destination where) {
        if(result.size()<3) result.push_back({id,jobId,title,detail,where});
    };
    if(pendingDecision(w)) add(w.primary,0,"经营条件发生变化",decisionMessage(w),Priority::Policy);
    if(overdueBalance(w)) {
        const auto limit=liquidationDate(w);
        add(w.primary,0,"逾期 "+cash(w,overdueBalance(w)),limit?
            "清算期限 "+stamp(limit)+"，尽快回款、还债或协商重组":"优先催收、还债或协商重组",Priority::Cashflow);
    }
    for(auto phase:{Stage::Overdue,Stage::Review,Stage::Ready,Stage::Accepted}) {
        const Job* first=nullptr;
        for(const auto& j:w.jobs) {
            if(j.stage!=phase || (phase==Stage::Accepted && j.deadline>w.now+Day)) continue;
            if(!first || (j.deadline && j.deadline<first->deadline)) first=&j;
        }
        if(first) {
            const auto& j=*first;
            add(j.site,j.id,"网点 #"+to_string(j.site)+" · "+stageName(j.stage)+" #"+to_string(j.id),
                status(w,j)+(j.deadline && beforeDelivery(phase)?" · 期限 "+stamp(j.deadline):""),Priority::Work);
        }
    }
    const auto gap=sevenDayGap(w);
    if(gap && !overdueBalance(w))
        add(w.primary,0,"七日资金缺口 "+cash(w,gap),"先核对应收与付款日，再补货或扩张",Priority::Cashflow);
    const auto* u=site(w,selected);
    if(u && trading(*u)) {
        const auto q=feasibleOffer(w,selected,u->authorized!=0);
        auto issue=u->authorized && q.reason.empty()?delegationBlock(w,*u,q):std::string();
        if(u->kind==Bank && q.principal && !q.reason.empty())
            add(selected,0,"需调整贷款条件",q.reason,Priority::Pricing);
        else if(!issue.empty()) add(selected,0,"授权未覆盖新业务",issue,Priority::Team);
        else if(q.reason.empty() && q.contribution<=0)
            add(selected,0,"当前报价无法覆盖成本",tradingAdvice(w,selected,q),Priority::Pricing);
        else if(u->delivered && !u->authorized && operatingLimits(w,*u).ownerOnly())
            add(selected,0,"业主亲自经营","执照限本人摆摊。比较不同客群的售价、进货成本与预计销量",Priority::Pricing);
        else if(u->delivered && !u->authorized && (starting(*u) || !highBarrier(u->kind) || u->specialistDone))
            add(selected,0,"把日常业务交给团队",u->staff<2?"招聘一名同事后可分配岗位":
                "设置采购、签约、交付和催收权限",Priority::Team);
    }
    return result;
}
namespace {
int serialMonth(Tick t) {const auto d=date(t);return d.year*12+d.month;}
int paidMonths(const World& w) {
    const int month=serialMonth(w.now);
    return int(w.receiptMonth==month-1 && w.lastMonthCash>0)+
           int(w.priorReceiptMonth==month-2 && w.priorMonthCash>0);
}
}
std::string challengeStatus(const World& w) {
    if(w.challengeDone) {
        // Preserve the result at the deadline. Later trading must not
        // recalculate the player's score with a different cash balance.
        for(auto it=w.branches.rbegin();it!=w.branches.rend();++it)
            if(it->note.find("26 周挑战")==0) return it->note;
        return w.won?"26 周挑战已达成":"挑战结束，继续自由经营";
    }
    if(w.legacyChallenge) return "原版挑战 · 交付 10 笔，净资产增加 50%，清偿借款，未获救助、重组或清算";
    return "26 周 · 主营净利润 "+cash(w,operatingProfit(w))+" / "+cash(w,(w.initial+1)/2)+
        " · 前两个月回款 "+to_string(paidMonths(w))+"/2"+
        (w.book.get(Borrowings)?" · 待还借款":" · 无借款")+
        (overdueBalance(w)?" · 有逾期":"")+(w.failures?" · 已救助、重组或清算":"");
}
std::string breakEven(const World& w,int id,const Quote& q) {
    const auto* u=site(w,id);
    if(!u || !q.reason.empty()) return q.reason;
    if(q.contribution<=0) return "无法覆盖直接成本，先改价、降本或换客群";
    const Amount cost=siteCost(w,*u);
    const Tick days=std::max<Tick>(1,(q.ready-w.now+Day-1)/Day);
    const Amount overhead=cost*days;
    const Amount needed=1+(overhead-1)/q.contribution;
    if(!q.starter && u->kind==Broker) {
        const auto policies=1+(cost*365-1)/q.contribution;
        return "首年约需 "+to_string(policies)+" 份保单覆盖固定开支，服务上限 "+to_string(q.clientLimit)+
            (policies>q.clientLimit?"，建议提高每单贡献或扩容":"");
    }
    if(!q.starter && u->kind==Fund) {
        const auto monthly=(q.mandated?q.service:q.total)-q.fee;
        if(monthly<=0) return "管理费不足以覆盖每月服务成本";
        return "每 30 天固定支出 "+cash(w,cost*30)+"，约需 "+to_string(1+(cost*30-1)/monthly)+" 户持续付费";
    }
    return to_string(days)+" 天固定支出 "+cash(w,overhead)+"，需 "+to_string(needed)+" 笔同类业务保本"+
        (days>1 && needed>q.capacity?"，目前产能不足":"");
}
std::string tradingAdvice(const World& w,int id,const Quote& q) {
    const auto* u=site(w,id);
    if(!u) return "请选择网点";
    if(!q.reason.empty()) return q.reason;
    if(q.contribution<=0)
        return "预计亏损或无贡献。"+std::string(u->kind==Bank && !q.starter?"调整利率、审核标准或期限":"提高单价、降低成本或更换客群");
    const auto gap=fundingGap(w,q);
    if(gap) return "回款前还差 "+cash(w,gap)+"，缩小批量、催收或安排融资";
    return q.feedback;
}
namespace engine {
void orderBills(World& w) {
    if(w.bills.size()<2) return;
    std::stable_sort(w.bills.begin(),w.bills.end(),[](const Bill& left,const Bill& right) {
        if(bool(left.arrears)!=bool(right.arrears)) return left.arrears!=0;
        return left.arrears?left.arrears<right.arrears:left.due<right.due;
    });
}
std::string policyNotice(int id) {return "网点 #"+to_string(id)+" 暂缓新签 · ";}
bool viable(const World& w,int id,const Quote& q) {
    const auto* u=site(w,id);
    return u && q.reason.empty() && q.contribution>0 && !fundingGap(w,q);
}
std::string delegationBlock(const World& w,const Unit& u,const Quote& q) {
    if(!q.reason.empty()) return q.reason;
    const auto fee=q.mandated?q.service:q.total;
    if(q.contribution<=0 || q.contribution<ratio(fee,u.minMargin,10000))
        return "未达到最低贡献率 "+pct(u.minMargin)+"，请检查成本与报价";
    if(q.defaultBps>u.riskLimit) return "预计逾期概率 "+pct(q.defaultBps)+" 超过授权限额 "+pct(u.riskLimit);
    const auto held=outstandingCommitments(w,u.id);
    if(u.spent+held+q.commitment>u.budget)
        return "整笔业务需 "+cash(w,q.commitment)+"，今日授权还剩 "+cash(w,std::max<Amount>(0,u.budget-u.spent-held));
    const auto left=availableCapital(w)-q.upfront-q.bridge-outstandingCommitments(w);
    if(left<0) return "回款前还缺 "+cash(w,-left)+"，请缩量、催收或安排融资";
    if(left<u.reserve) return "预计最低余额 "+cash(w,left)+"，低于现金底线 "+cash(w,u.reserve)+"，请复核授权";
    return {};
}
void recordSale(Unit& u,const Job& j) {
    auto& c=u.customers[j.segment];
    const int counted=std::min(1000000000-c.sold,j.output);
    c.sold+=counted;
    c.returning+=std::min(j.returning,counted);
    if(j.extensions) u.loyalty=std::max(0,u.loyalty-3);
}
void recordRenewal(Unit& u,const Job& j) {
    auto& c=u.customers[j.segment];
    const int counted=std::min(1000000000-c.sold,j.output);
    c.sold+=counted;c.returning+=counted;
    ++u.repeated;
}
void recognizeCustomer(World& w,Unit& u,Job& j,Amount amount) {
    if(amount<=0) return;
    u.receipts=std::min(MaxAmount,u.receipts+amount);
    u.collectedToday=std::min(MaxAmount,u.collectedToday+amount);
    w.customerCash=std::min(MaxAmount,w.customerCash+amount);
    if(j.rated) return;
    j.rated=true;
    auto& c=u.customers[j.segment];
    if(j.promoted) c.acquiredSales=std::min(MaxAmount,c.acquiredSales+ratio(amount,j.promoted,j.units));
    if(j.stage==Stage::Overdue || j.extensions) return;
    const auto lot=j.starter?1:route(j.kind).lot;
    // A fee paid by a bank is not a repaid loan. A recurring client is
    // already in service and should only count again at an actual renewal.
    if((j.starter && starting(u)) || (!j.starter && j.kind!=Bank && !recurring(j.kind)))
        c.regulars=std::min(20*lot,c.regulars+j.output);
    // Ten fragments of the same delivery earn the same credit as one lot.
    u.creditUnits+=j.output;
    const int earned=u.creditUnits/lot;
    u.creditUnits%=lot;
    u.paidBatches=std::min(1000000000,u.paidBatches+earned);
    u.loyalty=bounded(u.loyalty+earned*(j.quality==0?-2:j.quality+1),0,100);
    if(w.credit<75 && !overdueBalance(w)) w.credit=std::min(75,w.credit+earned);
    if(j.starter && j.delegated && starting(u) && w.attention.empty()) {
        const auto p=permit(w,u.id);
        if(u.paidBatches==p.completed)
            notice(w,"网点 #"+to_string(u.id)+" 起步服务达标。"+
                (p.mandateGap.empty()?"可以申请持牌合作":p.gap.empty()?"可以申请自营资格":p.gap)+"，请查看「员工授权」。");
    }
}
void closeCustomers(World&,Unit& u) {
    if(u.collectedToday>0) ++u.tradingDays;
    u.collectedToday=0;
    for(auto& c:u.customers) {
        if(!c.served && c.regulars) c.regulars-=std::max(1,c.regulars/20);
        c.served=0;
    }
}
void closeCredit(World& w) {
    if(w.customerCash>0 && w.book.profit()>w.monthProfit && !overdueBalance(w)
        && availableCapital(w)>=dailyCost(w)*7)
        w.credit=std::min(100,w.credit+2);
    else if(w.book.profit()<w.monthProfit && w.credit>40) w.credit-=2;
    w.priorReceiptMonth=w.receiptMonth;w.receiptMonth=serialMonth(w.now)-1;
    w.priorMonthCash=w.lastMonthCash;w.lastMonthCash=w.customerCash;w.customerCash=0;
}
void resetCashHistory(World& w) {
    w.rescueLate=0;
    w.receiptMonth=w.priorReceiptMonth=0;
    w.customerCash=w.lastMonthCash=w.priorMonthCash=0;
}
void evaluateChallenge(World& w) {
    if(!w.spec.challenge || w.challengeDone || w.now<at(w.spec.year)+181*Day+80) return;
    w.challengeDone=true;
    std::string gaps;
    auto missing=[&](const std::string& text) {
        if(!gaps.empty()) gaps+="、";
        gaps+=text;
    };
    if(w.legacyChallenge) {
        const auto equity=w.initial*3/2;
        if(w.book.equity()<equity) missing("净资产差 "+cash(w,equity-w.book.equity()));
        if(w.completed<10) missing("少交付 "+to_string(10-w.completed)+" 笔");
    } else {
        const auto gap=(w.initial+1)/2-operatingProfit(w);
        if(gap>0) missing("主营净利差 "+cash(w,gap));
        if(paidMonths(w)<2) missing("回款月数 "+to_string(paidMonths(w))+"/2");
        if(overdueBalance(w)) missing("仍有逾期");
    }
    if(w.book.get(Borrowings)) missing("借款未清");
    if(w.failures) missing("有救助、重组或清算记录");
    w.won=gaps.empty();
    const auto result=w.won?"26 周挑战达成 · 交付 "+to_string(w.completed)+" 笔，主营净利 "+cash(w,operatingProfit(w)):
        "26 周挑战未达成 · "+gaps;
    append(w.branches,Event{w.now,result},64);
    notice(w,result+"。可继续自由经营。");
}
void checkSolvency(World& w) {
    const auto end=liquidationDate(w);
    if(!end) return;
    if(w.now>=end) {
        Command c;c.site=w.primary;c.op=Op::Liquidate;
        corporate(w,c);
        notice(w,"逾期 14 天仍未解决，企业已清算。查看清算记录后可再创业。");
    } else if(w.now==end-14*Day || w.now==end-Day) {
        notice(w,"拟真模式 · 逾期 "+cash(w,overdueBalance(w))+"。请在 "+stamp(end)+
               " 前催收、还款或联系债权人重组，否则将清算。");
    }
}
} // namespace engine
} // namespace world
