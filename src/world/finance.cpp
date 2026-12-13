#include "engine.hpp"

namespace world {
namespace engine {
namespace {
void lenderPost(World& w,Job& j,int debit,int credit,Amount value,const std::string& text) {
    if(j.mandated) unit(w,j.site).institution.post(debit,credit,value);
    else pay(w,j.site,j.id,debit,credit,value,text);
}
void serviceFee(World& w,Unit& u,Job& j,Amount gross,Amount fee,const std::string& memo) {
    if(j.mandated) {
        u.institution.post(Cash,Fees,gross);
        u.institution.post(Operations,Cash,fee);
    }
    pay(w,u.id,j.id,Cash,Fees,j.mandated?fee:gross,j.mandated?"持牌合作服务费":memo);
    const auto earned=j.mandated?fee:gross;
    j.received+=earned;
    recognizeCustomer(w,u,j,earned);
}
void discharge(World& w,Job& j) {
    if(j.loss) lenderPost(w,j,Allowance,CreditLoss,j.loss,"冲回本笔风险准备");
    j.loss=0;
}
void serviceFund(World& w,Unit& u,Job& j) {
    const auto random=mix(w.spec.seed,j.id,unsigned(w.now/Day));
    const int marketReturn=bounded(economy(u.city,w.now,pathAt(w,u.city)).growth,-2000,2000)/12;
    const int change=marketReturn+(int(random%901)-440)*(1+j.risk)/2+u.skill*3;
    const Amount before=j.exposure;
    const Amount gross=ratio(before,10000+change,10000);
    const Amount management=interest(before,j.rate,30);
    // Calculate incentive fees on the investor's gain after base fees.
    const Amount net=gross-management;
    const Amount incentive=j.risk==2 && net>j.principal?(net-j.principal)/10:0;
    const Amount fees=std::min(gross,management+incentive);
    j.exposure=gross-fees;
    j.principal=std::max(j.principal,j.exposure);
    serviceFee(w,u,j,fees,fees/2,"受托管理费及约定业绩报酬");
    settleCost(w,u.id,Operations,j.fee,"组合托管及服务成本");
    if(j.renewals) recordRenewal(u,j);
    ++j.renewals;
    if(change< -350) {
        // A partial redemption removes the same share of the high-water
        // mark. It cannot turn a loss into a fee or reset the remaining loss.
        const auto kept=j.exposure-j.exposure/3;
        if(j.exposure) j.principal=ratio(j.principal,kept,j.exposure);
        j.exposure=kept;
        u.loyalty=std::max(0,u.loyalty-4);
        note(w,"组合回撤，客户赎回部分资产。受托资产与自有现金分账。");
    }
    if(!trading(u) || j.exposure<before/2 || change< -550 || j.renewals>=120 || random%53==2) {
        j.exposure=0;
        j.stage=Stage::Completed;
        note(w,"委托到期或客户赎回，停止计提管理费。");
    } else j.due=w.now+30*Day;
}
void serviceBroker(World& w,Unit& u,Job& j) {
    const auto r=mix(w.spec.seed,j.id,unsigned(w.now/Day));
    if(!j.renewals) {
        serviceFee(w,u,j,j.gross,j.service,"承保机构结算经纪佣金");
        j.stage=Stage::Active;
        j.due=w.now+30*Day;
        ++j.renewals;
    } else if(j.renewals==1) {
        const int lapse=j.legacy?100*bounded(5+4*j.risk-u.skill,1,20):j.chance;
        if(int(r%10000)<lapse) {
            settleCost(w,u.id,Fees,j.received,"冷静期内退保冲回佣金");
            if(j.mandated) {
                u.institution.post(Cash,Operations,j.received);
                u.institution.post(Fees,Cash,j.gross);
            }
            j.stage=Stage::Completed;
            ++u.returned;
            note(w,"保单已退，佣金冲回。客户保费从未计入公司现金。");
        } else {j.due=w.now+335*Day;++j.renewals;}
    } else if(trading(u) && int(r%100)<bounded(u.loyalty+u.skill*3,10,96) && j.renewals<12) {
        serviceFee(w,u,j,j.gross,j.service,"续保佣金");
        ++j.renewals; recordRenewal(u,j);
        j.due=w.now+365*Day;
    } else {
        j.stage=Stage::Completed;
        note(w,"客户未续保，保单服务结束。");
    }
}
}
void financeDelivery(World& w,Unit& u,Job& j) {
    if(j.kind==Bank) {
        const Book& issuer=j.mandated?u.institution:w.book;
        require((j.mandated?issuer.cash():availableCapital(w))>=j.principal+j.service,
                "流动资金不足，等待回款、补充资本或取消申请");
        require(issuer.equity()*5>=issuer.get(LoanBook)+j.principal,"贷款超过资本限额");
        auto& borrower=actor(w,j.client);
        require(!borrower.insolvent,"借款人已停业，取消放款");
        lenderPost(w,j,LoanBook,Cash,j.principal,"放款，本金转为贷款资产");
        borrower.book.post(Cash,Borrowings,j.principal);
        lenderPost(w,j,CreditLoss,Allowance,j.loss,"该笔贷款预计信用损失");
        if(j.mandated) {
            u.institution.post(Operations,Cash,j.service);
            pay(w,u.id,j.id,Cash,Fees,j.service,"银行核准放款，结算材料服务费");
            j.received=j.service;
            recognizeCustomer(w,u,j,j.service);
        }
        settleCost(w,u.id,Operations,j.fee,"放款渠道及跨境结算");
        j.exposure=j.principal;
        j.stage=Stage::Active;
        j.due=w.now+j.term*Day;
        note(w,(j.mandated?"合作方收取利息，本企业服务费 ":"贷款已发放，预计利息 ")+cash(w,j.mandated?j.service:j.gross)+"，到期日 "+stamp(j.due));
    } else if(j.kind==Broker) {
        j.stage=Stage::Invoiced;
        j.due=w.now+j.term*Day;
        settleCost(w,u.id,Operations,j.fee,"保险渠道及跨境服务费");
        note(w,"保单生效。保费由承保机构收取，本公司等待佣金结算。");
    } else {
        j.exposure=j.principal;
        j.stage=Stage::Active;
        j.due=w.now+30*Day;
        note(w,"客户委托已经建仓，受托资产 "+cash(w,j.exposure)+" 单独记录。");
    }
    complete(w,u,j);
}
void resolveLoan(World& w,Unit& u,Job& j,Op action) {
    auto& borrower=actor(w,j.client);
    const Amount principal=j.exposure;
    const bool delinquent=j.stage==Stage::Overdue;
    require(principal>0 && (delinquent || w.now>=j.due),"贷款尚未到期");
    if(action==Op::Extend) {
        require(delinquent && j.extensions<2,"只可对逾期贷款展期两次");
        ++j.extensions; j.due=w.now+15*Day; j.stage=Stage::Active;
        j.funding+=interest(principal,365,15);
        j.chance=std::max(1,j.chance/2);
        note(w,"展期 15 天，保留原本金和减值准备，增加资金成本。");
        return;
    }
    const Amount available=borrower.book.cash();
    const bool writtenOff=action==Op::WriteOff;
    Amount paid=writtenOff ? 0:std::min(available,delinquent?ratio(principal,10000-j.lgd,10000):principal);
    Amount earned=paid==principal?std::min(available-paid,j.gross):0;
    discharge(w,j);
    borrower.book.post(Borrowings,Cash,paid);
    borrower.book.post(Funding,Cash,earned);
    lenderPost(w,j,Cash,LoanBook,paid,"收回贷款本金");
    lenderPost(w,j,Cash,InterestIncome,earned,"实收贷款利息");
    if(paid<principal) {
        lenderPost(w,j,CreditLoss,LoanBook,principal-paid,"贷款核销，扣除已收回本金");
        borrower.book.post(Borrowings,OtherIncome,principal-paid);
        ++borrower.defaults;
        ++u.failures;
        w.credit=std::max(0,w.credit-3);
    }
    // The funding estimate is a pricing hurdle. Actual borrowing and deposit interest
    // is charged once, by the daily balance-sheet process.
    j.exposure=0;
    if(!j.mandated) {j.received=paid+earned;recognizeCustomer(w,u,j,earned);}
    if(!delinquent && !j.extensions && paid==principal && earned==j.gross) {
        auto& c=u.customers[j.segment];
        c.regulars=std::min(20*route(Bank).lot,c.regulars+j.output);
    }
    j.stage=Stage::Completed;
    releaseReservation(w,j);
    note(w,(j.mandated?"合作机构收回本金 ":"本金收回 ")+cash(w,paid)+" · 利息 "+cash(w,earned)+" · 估算资金占用 "+cash(w,j.funding));
}
void financeEvent(World& w,Unit& u,Job& j) {
    if(j.kind==Fund) {serviceFund(w,u,j);return;}
    if(j.kind==Broker) {serviceBroker(w,u,j);return;}
    auto& borrower=actor(w,j.client);
    const auto roll=int(mix(w.spec.seed,j.id,unsigned(w.now/Day))%10000);
    // Each financed working-capital cycle can earn an operating return.
    // Recognize it just once, not again on extension, or after a failed cycle.
    if(!j.extensions && !borrower.insolvent && roll>=j.chance && borrower.book.cash()>=j.exposure) {
        const auto e=economy(borrower.city,w.now,pathAt(w,borrower.city));
        const int yield=bounded(e.lending+210+e.growth/4+roll%301-150,0,5000);
        borrower.book.post(Cash,Sales,interest(j.exposure,yield,j.term));
    }
    if(borrower.insolvent || borrower.book.cash()<j.exposure+j.gross || roll<j.chance) {
        j.stage=Stage::Overdue;
        ++u.late;
        notice(w,"贷款逾期，可催收、展期或核销 #"+to_string(j.id),j.id);
    } else resolveLoan(w,u,j,Op::Collect);
}
} // namespace engine
} // namespace world
