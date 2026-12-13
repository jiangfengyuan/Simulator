#include "engine.hpp"

namespace world {
using namespace engine;
namespace {
void unrestricted(const World& w) {
    require(!overdueBalance(w),"有逾期账款，请先清偿或达成重组安排");
    require(w.now>=w.restrictedUntil,"重组观察期至 "+stamp(w.restrictedUntil,false)+"，暂缓扩张");
    require(w.book.equity()>0 && w.credit>=45,"先恢复正净资产和企业信用");
}
void remember(World& w,const std::string& event) {
    append(w.branches,Event{w.now, std::string(route(mainSite(w).kind).business)+" · "+event+
        "    交付 "+to_string(w.completed)+" 笔    净资产 "+cash(w,w.book.equity())},64);
}
void settleBills(World& w,Amount amount,bool closing=false);
void liquidate(World& w) {
    for(auto& j:w.jobs) {
        if(!j.client) continue;
        Firm& f=actor(w,j.client);
        releaseReservation(w,j);
        // A dissolved intermediary cannot forgive the bank's customers.
        // The borrower's principal survives as external debt in marketCycle.
        if(!j.starter && j.kind==Bank && j.exposure) continue;
        if(j.stage==Stage::Invoiced || j.stage==Stage::Overdue) {
            const auto amount=std::min(j.gross-j.advance,f.book.cash());
            debtorPays(f,amount);
            pay(w,j.site,j.id,Cash,Receivables,amount,"清算收回应收账款");
        }
    }
    // Simplified liquidation waterfall. The remaining book belongs to the
    // estate. No old assets can be transferred into a restarted company.
    pay(w,0,0,Deposits,Cash,std::min(-w.book.get(Deposits),w.book.cash()),"清算兑付存款");
    for(const auto& j:w.jobs) if(j.advance && (j.stage==Stage::Accepted || j.stage==Stage::Working ||
        j.stage==Stage::Review || j.stage==Stage::Ready || j.stage==Stage::Transit)) {
        const auto refund=std::min(j.advance,w.book.cash());
        pay(w,j.site,j.id,Advances,Cash,refund,"清算退还客户预付");
        if(j.client) {
            auto& buyer=actor(w,j.client).book;
            buyer.post(Cash,Work,refund);
            buyer.post(CreditLoss,Work,j.advance-refund);
        }
    }
    settleBills(w,w.book.cash(),true);
    for(auto& bill:w.bills) if(bill.supplier) {
        auto& f=actor(w,bill.supplier);
        f.book.post(CreditLoss,Receivables,bill.amount);
        ++f.defaults;
    }
    const auto ordinary=-w.book.get(Borrowings)-w.rescue;
    if(w.lender && ordinary>0) {
        auto& lender=actor(w,w.lender);
        const auto paid=std::min(ordinary,w.book.cash());
        pay(w,0,0,Borrowings,Cash,paid,"清算偿还经营借款");
        lender.book.post(Cash,LoanBook,paid);
        lender.book.post(CreditLoss,LoanBook,ordinary-paid);
        if(paid<ordinary) ++lender.defaults;
    }
    for(auto& f:w.firms) {f.stakeCost=0; f.equityShare=0;}
    w.bills.clear(); w.jobs.clear(); w.path.jobs=0;
    w.ventures.clear();w.earnings.clear();w.otherPaths.clear();
}
void settleBills(World& w,Amount amount,bool closing) {
    orderBills(w);
    std::string blocked;
    for(auto& b:w.bills) if(amount>0 && b.amount>0) {
        const auto gate=billBlock(w,b);
        if(!gate.empty()) {blocked=gate;continue;}
        const Amount part=std::min(amount,b.amount);
        pay(w,b.site,0,Payables,Cash,part,"支付欠款");
        if(b.supplier) receive(actor(w,b.supplier),part);
        amount-=part; b.amount-=part;
    }
    if(!closing && amount>0) need(blocked);
    w.bills.erase(std::remove_if(w.bills.begin(),w.bills.end(),[](const Bill& b){
        return b.amount==0;
    }),w.bills.end());
}
void sellStake(World& w,Firm& f) {
    require(f.equityShare>0 && f.equityShare<100,"没有可转让的少数股权");
    const Amount value=ratio(businessValue(f),f.equityShare,100);
    const Amount cost=f.stakeCost;
    pay(w,0,0,Cash,Investments,std::min(value,cost),"转让少数股权");
    if(value>cost) {
        pay(w,0,0,Cash,OtherIncome,value-cost,"股权转让收益");
        w.capex+=value-cost; // the entire disposal receipt is investing cash flow
    }
    if(value<cost) pay(w,0,0,CreditLoss,Investments,cost-value,"股权处置损失");
    f.stakeCost=0;
    f.equityShare=0;
}
}
Amount entryQuote(const World& w,int target,int kind) {
    auto m=market(target,w.now,kind,pathAt(w,target));
    return std::max<Amount>(1,baseAmount(w,target,(m.rent+m.wage)*14+m.input*(highBarrier(kind)?1:route(kind).lot)));
}
Amount investmentQuote(const World& w,int siteId,int share) {
    auto* u=site(w,siteId);
    if(!u || share<=0 || share>49 || !canIssueShares(w,*u)) return 0;
    const Amount days=std::max<Amount>(30,(w.now-w.foundedAt)/Day+1);
    const Amount profit=std::max<Amount>(0,operatingProfit(w)-w.book.get(Receivables));
    const Amount forward=ratio(profit,120,days);
    const Amount valuation=std::max<Amount>(0,w.book.equity()-w.book.get(Receivables)/2)+
        std::min<Amount>(forward,w.initial*10);
    return std::max<Amount>(0,ratio(valuation,share,100-share));
}
namespace engine {
std::string corporate(World& w,const Command& cmd) {
    auto& u=unit(w,cmd.site);
    const Amount value=cmd.value;
    const auto expenses=dailyCost(w);
    const auto net=w.book.equity();
    const auto debt=-w.book.get(Borrowings);
    switch(cmd.op) {
        case Op::Mandate: {
            const auto p=permit(w,u.id);
            need(p.mandateGap);
            unrestricted(w);
            pay(w,u.id,0,Operations,Cash,p.cost,"合作机构审核与系统接入");
            for(auto& customer:u.customers) customer.regulars=0;
            u.mandated=true;u.specialistDone=false;u.authorized=0;
            u.price=100;u.demandUsed=0;u.stopUntil=w.now+Day;
            u.institution.post(Cash,Capital,std::max(p.capital,localMarket(w,u).price*20));
            return "持牌机构明日开始接收材料，客户资金与机构资本独立核算。本公司仅收服务费。";
        }
        case Op::Licence: {
            const auto p=permit(w,u.id);
            need(p.gap);
            unrestricted(w);
            pay(w,u.id,0,Operations,Cash,p.cost,"专营资格及审核成本");
            if(starting(u)) for(auto& customer:u.customers) customer.regulars=0;
            u.licensed=true;u.mandated=false;u.specialistDone=false;
            if(financial(u.kind)) u.allocatedCapital=p.capital;
            u.authorized=0; u.price=100;
            u.demandUsed=0;
            u.stopUntil=w.now+Day;
            return "审核通过，1 日后启用"+std::string(route(u.kind).business)+"。先由本人办理第一笔专营业务。";
        }
        case Op::Deposit:
            require(u.kind==Bank && u.licensed && w.now>=u.stopUntil,"须取得银行资格并开业");
            require(value>0 && value-w.book.get(Deposits)<=std::max<Amount>(0,net)*3,
                    "存款募集受净资本限制");
            pay(w,u.id,0,Cash,Deposits,value,"客户存入资金，形成负债");
            return "客户资金须付息并保留流动性，不能计入收入";
        case Op::ReturnDeposit:
            require(u.kind==Bank && u.licensed && value>0 && value<=-w.book.get(Deposits),"存款余额不足");
            pay(w,u.id,0,Deposits,Cash,value,"兑付客户存款");return "已归还存款本金";
        case Op::Loan: {
            const auto limit=std::max<Amount>(0,ratio(net,w.credit,50));
            require(value>0 && value+debt<=limit && w.credit>=35,"按净资产及信用，可再借 "+cash(w,std::max<Amount>(0,limit-debt)));
            require(w.now>=w.restrictedUntil && !w.rescue,"重组或救助期间不可新增普通借款");
            auto& f=actor(w,w.lender && debt>w.rescue?w.lender:firmId(mainSite(w).city,2));
            require(!f.insolvent && f.book.cash()>=value,"本地出资企业暂时无法出借");
            f.book.post(LoanBook,Cash,value);
            w.lender=f.id;
            pay(w,u.id,0,Cash,Borrowings,value,"取得浮息经营借款");
            return "本金列为负债，当前年利率 "+pct(localMarket(w,mainSite(w)).econ.lending)+"，每日计息";
        }
        case Op::Repay: {
            require(value>0 && value<=debt-w.book.get(Payables),"超过应付与借款余额");
            const Amount bills=std::min(value,-w.book.get(Payables));
            settleBills(w,bills);
            const auto principal=value-bills;
            if(principal) {
                const auto aid=std::min(principal,w.rescue);
                w.rescue-=aid;
                pay(w,u.id,0,Borrowings,Cash,principal,"偿还借款本金");
                if(principal>aid && w.lender) actor(w,w.lender).book.post(Cash,LoanBook,principal-aid);
                if(!w.rescue) w.rescueDue=w.rescueLate=0;
            }
            clearAttention(w,0);
            return "先结清应付，再归还救助及经营借款";
        }
        case Op::Investor: {
            require(u.tradingDays>=5 && w.credit>=55 && net>0,"所选网点至少有 5 个回款日，并保持正净资产和信用");
            require(value>=5 && value<=49,"单次出让 5% 至 49%");
            const int remaining=w.ownerShare*(100-int(value))/100;
            require(remaining>=51,"创办人须保留至少 51% 的表决权");
            auto price=investmentQuote(w,u.id,int(value));
            require(price>0,"当前无法完成估值");
            pay(w,u.id,0,Cash,Capital,price,"引入股东，实收资本增加");
            w.ownerShare=remaining;
            return "引入股东后创办人持股 "+to_string(remaining)+"%，月末按约定分配盈利";
        }
        case Op::Rescue: {
            require(w.spec.difficulty==Difficulty::Standard,"拟真模式请催收、转让股权、融资或协商债务重组");
            require(!w.rescued && w.now>=w.restrictedUntil,"本轮创业已申请救助或仍处于限制期");
            require(availableCapital(w)<expenses*7 || net<=0,"仅在现金不足 7 日或资不抵债时开放救助");
            w.rescue=std::max<Amount>(expenses*30,w.initial/2);
            w.rescueDue=w.now+180*Day;
            w.rescued=true;
            pay(w,u.id,0,Cash,Borrowings,w.rescue,"资金救助，180 日后偿还");
            w.restrictedUntil=w.now+90*Day;
            ++w.failures; w.credit=std::max(20,w.credit-15);
            remember(w,"申请救助 "+cash(w,w.rescue)+"，到期日 "+stamp(w.rescueDue,false));
            clearAttention(w,0);
            return "借入 "+cash(w,w.rescue)+"，180 天到期，90 天内禁止扩张。已保留救助记录。";
        }
        case Op::Restructure: {
            require(w.now>=w.restrictedUntil,"仍在重组观察期");
            require(debt>0 || !w.bills.empty(),"当前没有需要重组的借款或应付");
            require(availableCapital(w)<expenses*14 || net<=0,"财务尚未达到重组条件");
            for(auto& b:w.bills) {b.due=std::max(b.due,w.now+30*Day);b.arrears=0;}
            if(w.rescue) {w.rescueDue=std::max(w.rescueDue,w.now+90*Day);w.rescueLate=0;}
            const auto swap=(debt-w.rescue)/3;
            if(swap && w.ownerShare>=65) {
                pay(w,u.id,0,Borrowings,Capital,swap,"债权人以部分债权换股");
                if(w.lender) actor(w,w.lender).book.post(Investments,LoanBook,swap);
                w.ownerShare-=14;
            }
            w.restrictedUntil=w.now+90*Day; ++w.failures; w.credit=std::max(20,w.credit-12);
            remember(w,"债务重组，限制扩张至 "+stamp(w.restrictedUntil,false));
            clearAttention(w,0);
            return "应付延期 30 天，满足条件的债务部分转股，90 天内限制扩张";
        }
        case Op::Liquidate: {
            require(!w.bankrupt,"已清算");
            const auto limit=liquidationDate(w);
            if(w.spec.challenge && !w.legacyChallenge && !w.challengeDone) {
                w.challengeDone=true;
                append(w.branches,Event{w.now,"26 周挑战未达成 · 提前清算，重新创业后可自由经营"},64);
            }
            remember(w,(limit && limit<=w.now?"逾期满 14 天自动清算，清算前负债 ":"自愿清算，清算前负债 ")+cash(w,w.book.liabilities()));
            liquidate(w);
            w.bankrupt=true; ++w.failures; w.credit=35; w.restrictedUntil=w.now+90*Day;
            notice(w,"企业已清算，封存原账。可以保留经营经历重新创业。");
            return "终止全部业务，记录破产，原账封存至再次创业";
        }
        case Op::Restart: {
            require(w.bankrupt,"须先清算原企业");
            const int k=cmd.option;
            need(eligibility(w.spec.city,w.now,k,w.path));
            Unit replacement;
            replacement.entered=w.now;w.primary=1;
            replacement.kind=k; replacement.city=w.spec.city; replacement.licensed=!highBarrier(k);
            w.sites.assign(1,replacement);
            auto& first=w.sites.front();
            const auto local=localMarket(w,first);
            first.rate=bounded(local.econ.lending+149,150,3000);
            w.initial=std::max<Amount>(local.capital/2,(local.rent+local.wage)*18);
            first.budget=w.initial/2; first.reserve=(local.rent+local.wage)*3;
            w.book=Book{}; w.foundedAt=w.now;
            w.opening=w.initial; w.openingIncome=w.openingProfit=w.monthProfit=0;
            w.capex=0; w.rescue=0; w.rescueDue=0; w.interestRest=0; w.lender=0;
            w.ownerShare=100; w.rescued=false; w.bankrupt=false;
            w.spec.name.clear(); w.path.jobs=1;
            w.completed=0; w.dailyJobs=0; w.days.clear(); w.ledger.clear();
            resetCashHistory(w);
            pay(w,1,0,Cash,Capital,w.initial,"再创业启动资本"); w.financeFlow=0;
            clearAttention(w,0);
            syncCity(w,first);
            remember(w,"再创业，已保留 "+to_string(w.failures)+" 次经营危机记录");
            return "保留失败经历及限制期，重新开业";
        }
        case Op::Partner:
            if(cmd.target) need(tradeStatus(u.city,cmd.target,w.now,u.kind));
            u.partner=cmd.target;
            if(u.tradeReview) {
                u.tradeReview=false;u.ruling.clear();u.changed=w.now;
                clearAttention(w,0);
                if(pendingDecision(w)) notice(w,decisionMessage(w));
            }
            syncCity(w,u);
            return u.partner?"已建立跨境联系，存量合同沿用原币种与交付地":"恢复本地经营，未关闭外地网点";
        case Op::Invest: case Op::Sell: case Op::Acquire: case Op::Branch: {
            auto* target=cmd.op==Op::Branch ? nullptr:&actor(w,cmd.target);
            if(cmd.op==Op::Sell) {
                need(expansionBlock(w,target->city,target->kind,Op::Sell));
                sellStake(w,*target);
                return "已转让股权并确认差额";
            }
            unrestricted(w);
            if(target) require(!target->insolvent && target->employees && target->equityShare<100,
                               "目标已退出或已由集团控制");
            const int id=target?target->city:cmd.target;
            const int k=target?target->kind:cmd.option;
            need(expansionBlock(w,id,k,cmd.op));
            if(cmd.op==Op::Invest) {
                require(target->equityShare<=20,"少数股权持有上限 40%，可改为收购");
                const auto amount=std::max<Amount>(1,businessValue(*target)/5);
                pay(w,u.id,0,Investments,Cash,amount,"买入 20% 股权");
                target->stakeCost+=amount; target->equityShare+=20;
                return "持股 "+to_string(target->equityShare)+"%，分红取决于该企业实际利润";
            }
            require(w.sites.size()<128,"集团网点数已达 128");
            Unit fresh;
            fresh.id=int(w.sites.size())+1; fresh.city=id; fresh.kind=k;
            fresh.licensed=!highBarrier(k);fresh.entered=w.now;
            fresh.entry=target?Establishment::Acquired:Establishment::Branch;
            auto conditions=localMarket(w,fresh);
            fresh.budget=conditions.capital/2;
            fresh.reserve=(conditions.wage+conditions.rent)*4;
            fresh.rate=bounded(conditions.econ.lending+149,150,3000);
            if(target) {
                require(target->role==1 && !target->contracted,"收购对象须是无在途委托的当地同行");
                const Amount price=ratio(businessValue(*target),100-target->equityShare,100);
                pay(w,u.id,0,Investments,Cash,price,"收购剩余经营权");
                target->equityShare=100; target->stakeCost+=price;
                target->lastResult=target->lastSales=0;
                fresh.staff=std::min(16,target->employees);
                fresh.equipment=2;
            } else {
                const Amount entry=entryQuote(w,id,k);
                pay(w,u.id,0,Equipment,Cash,entry,"新设网点装修与设备");
                fresh.assetValue=entry;
            }
            const int sample=target?0:chronicle::processingDays(id,w.now,k,!sameMarket(w.spec.city,id,w.now));
            fresh.stopUntil=w.now+(target?3:sample?sample:7)*Day;
            w.sites.push_back(fresh);
            syncCity(w,w.sites.back());
            auto& path=localPath(w,id);
            path.jobs+=fresh.staff;++path.entrants;
            path.influence+=sameMarket(w.spec.city,id,w.now)?3:8;
            return "新增网点 #"+to_string(fresh.id)+"，预计 "+stamp(fresh.stopUntil)+" 营业"+(sample?"（调查案例时长）":"（模拟筹办期）")+"。境外收益单独核验。";
        }
        default: throw std::invalid_argument("未知集团操作");
    }
}
} // namespace engine
} // namespace world
