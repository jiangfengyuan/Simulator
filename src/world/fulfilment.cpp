#include "engine.hpp"

namespace world {
namespace engine {
namespace {
Amount outstanding(const Job& j) {return j.gross-j.advance;}
int billingCity(const Unit& u,const Job& j) {
    return j.partner && j.kind!=Retail?j.partner:u.city;
}
Amount convertReceipt(const World& w,const Unit& u,const Job& j,Amount collected) {
    const Amount face=outstanding(j);
    if(!j.foreign || !collected || !face) return collected;
    const int city=billingCity(u,j);
    const auto then=currency(city,j.signedAt),now=currency(city,w.now);
    // If the conversion itself is unknown keep the contracted group value,
    // instead of booking an artificial gain on a change of currency name.
    if(then.book!=now.book && (then.estimated || now.estimated)) return collected;
    const auto inOldUnits=ratio(j.foreign,collected,face);
    return baseAmount(w,city,ratio(inOldUnits,now.scale,then.scale));
}
std::string ref(const Job& j) {return " #"+to_string(j.id);}
void cashFromBuyer(World& w,Job& j,Amount amount,int account,const std::string& reason) {
    if(j.client) {
        auto& customer=actor(w,j.client);
        require(customer.book.cash()>=amount,"客户无法支付预付或首期款项，请减少数量");
        customer.book.post(Work,Cash,amount);
    }
    pay(w,j.site,j.id,Cash,account,amount,reason);
}
void beginWork(World& w,Unit& u,Job& j) {
    require(staffing(w,u.id)<capacity(u),"工位已满，请先完成手头的业务");
    require(w.now>=u.stopUntil,"网点仍在筹备中");
    if(!j.starter && j.kind==Mine) require(u.resource>=j.units,"储量不足，请先勘探");
    if(!j.starter && stockBased(j.kind)) {
        const int grade=j.legacy?0:j.quality;
        const int have=usableStock(u,grade);
        require(have>=j.units,"缺少 "+to_string(std::max(0,j.units-have))+" "+
                route(j.kind).unit+gradeName(grade)+"或更高品质的库存，请采购或调拨");
        j.cost=takeStock(u,grade,j.units);
        pay(w,u.id,j.id,Work,Inventory,j.cost,"备料并占用库存");
    } else {
        pay(w,u.id,j.id,Work,Cash,j.cost,j.starter?"服务准备支出":route(j.kind).work);
    }
    if(!j.starter && j.kind==Mine) u.resource-=j.units;
    j.hold=j.fee+(j.kind==Bank && !j.starter && !j.mandated?j.principal:0);
    j.stage=Stage::Working; j.started=w.now;
    j.due=finishAt(w.now,j.duration,j.kind,j.starter,j.shift);
    u.payrollStaff=std::max(u.payrollStaff,u.staff);
    if(j.shift) u.overtime=std::max(u.overtime,u.staff);
}
void finishWork(World& w,Unit& u,Job& j) {
    const auto roll=int(mix(w.spec.seed,j.id,unsigned(j.started/Day))%100);
    const int k=j.kind;
    if(!j.starter && !j.extensions) {
        int threshold=0;
        if(k==Farm) {
            const int yield=bounded(78+roll/3+j.skill*2+j.quality*2,60,100);
            j.output=std::max(1,j.units*yield/100);
        } else if(k==Factory) threshold=16+j.shift*12-4*j.quality-3*j.skill;
        else if(k==Build) threshold=20-3*j.skill;
        else if(k==Research) threshold=37-4*j.skill;
        else if(k==Repair) threshold=18-4*j.skill;
        else if(k==Rental) threshold=12-3*j.skill;
        else if(k==Software) threshold=15-3*j.skill;
        else if(k==Power) threshold=j.units>=route(Power).lot?16-2*j.skill:0;
        else if(k==Water) threshold=12-3*j.skill;
        else if(k==Freight && roll<(j.segment==1?20:j.segment==2?7:12)) {
            j.due=w.now+16; ++j.extensions;
            notice(w,"路线延误 4 小时，已通知收货方。"+ref(j),j.id);
            return;
        }
        if(threshold>0 && w.spec.difficulty==Difficulty::Standard && !u.delivered) threshold/=2;
        if(roll<threshold) {
            j.stage=Stage::Review; ++u.returned;
            notice(w,productName(u)+" 需要追加处理。"+ref(j),j.id);
            return;
        }
        if(k==Build && j.advance<j.gross/2) {
            const Amount payment=j.gross/2-j.advance;
            if(!j.client || actor(w,j.client).book.cash()>=payment) {
                cashFromBuyer(w,j,payment,Advances,"工程进度款，尚待竣工");
                j.advance+=payment;
            }
        }
        if(k==Media) j.output=j.units;
    }
    j.stage=Stage::Ready;
    if(!(u.authorized&Fulfilment)) notice(w,actionName(w,j)+ref(j),j.id);
}
void handover(World& w,Unit& u,Job& j) {
    if(j.client) require(!actor(w,j.client).insolvent,"客户正在清算，请取消并处置在制品");
    if(!j.starter && financial(j.kind)) {
        pay(w,u.id,j.id,Operations,Work,j.cost,"金融服务审核与运营成本");
        financeDelivery(w,u,j);
        return;
    }
    if(j.partner && j.kind!=Retail) {
        int hours=border(u.city,j.partner,w.now,j.kind,pathAt(w,u.city)).transitHours;
        if(hours) {
            j.stage=Stage::Transit;
            j.due=w.now+hours*4;
            note(w,"已发往 "+std::string(cityName(j.partner,w.now))+"，预计 "+stamp(j.due)+" 签收。");
            return;
        }
    }
    invoice(w,u,j);
}
void renew(World& w,Unit& u,Job& j) {
    const auto roll=int(mix(w.spec.seed,j.id,unsigned(w.now/Day))%100);
    const int chance=bounded(u.loyalty+u.skill*4+j.quality*5-std::min(20,2*u.late),15,96);
    if(!trading(u) || u.tradeReview ||
       (j.partner && j.partner!=u.city && !tradeStatus(u.city,j.partner,w.now,j.kind).empty()) ||
       roll>=chance || j.renewals>=12 ||
       (j.client && (actor(w,j.client).insolvent || actor(w,j.client).book.cash()<j.gross))) {
        j.stage=Stage::Completed;
        note(w,productName(u)+" 到期，客户未续约。");
        return;
    }
    const auto amount=j.kind==Research || j.kind==Media ? j.gross/8:j.gross;
    cashFromBuyer(w,j,amount,Sales,j.kind==Media || j.kind==Research?"版权及技术许可":"到期续费");
    recognizeCustomer(w,u,j,amount);
    const Amount cost=j.kind==Property?j.cost/2:j.kind==School?j.cost:j.cost/4;
    settleCost(w,u.id,Operations,cost,"持续服务与维护");
    j.received+=amount; ++j.renewals; recordRenewal(u,j);
    j.due=w.now+30*Day;
}
}
void releaseReservation(World& w,Job& j) {
    if(j.client && j.reserve) {
        auto& customer=actor(w,j.client);
        require(customer.contracted>=j.reserve,"客户额度记录不一致");
        customer.contracted-=j.reserve;
        j.reserve=0;
    }
}
void accept(World& w,Unit& u,int count,bool manager) {
    const auto q=quote(w,u.id,count);
    need(q.reason);
    require(w.nextJob<1000000000,"业务编号已满");
    Job j;
    j.id=w.nextJob++; j.site=u.id; j.kind=u.kind; j.starter=q.starter; j.client=q.client;
    j.signedAt=w.now; j.duration=q.duration; j.term=q.term; j.price=q.price; j.delegated=manager;
    j.units=j.output=q.units; j.partner=u.partner; j.quality=u.quality;
    j.deadline=q.deadline;j.shift=u.shift;j.skill=u.skill;j.segment=u.segment;
    j.promoted=q.promoted;j.returning=q.returning;j.hold=q.commitment;
    j.chance=q.lapseBps?q.lapseBps:q.defaultBps;j.lgd=q.lgd;
    j.mandated=q.mandated; j.service=q.service; j.funding=q.funding;
    j.cost=q.cost; j.gross=q.total; j.fee=q.fee; j.principal=q.principal; j.risk=u.risk;
    j.rate=u.kind==Fund?120*u.price/100:u.rate;
    const int buyerCity=billingCity(u,j);
    if((j.starter || !financial(j.kind)) && buyerCity!=w.spec.city &&
       currency(buyerCity,w.now).book!=currency(w.spec.city,w.now).book)
        j.foreign=foreignAmount(w,buyerCity,j.gross);
    if(j.kind==Bank && !j.starter) {
        j.loss=q.riskLoss;
        auto& pool=u.customers[j.segment];
        pool.regulars=std::max(0,pool.regulars-j.returning);
    }
    if(j.client) {
        auto& customer=actor(w,j.client);
        j.reserve=j.kind==Bank && !j.starter?j.principal:j.gross;
        customer.contracted+=j.reserve;
        ++customer.contracts;
    }
    if(!j.starter && (j.kind==Build || j.kind==School || j.kind==Sports || j.kind==Hotel)) {
        j.advance=j.gross/(j.kind==Build?5:2);
        cashFromBuyer(w,j,j.advance,Advances,"预收款，交付后确认收入");
    }
    u.demandUsed+=j.units;
    u.customers[j.segment].served+=j.units;
    w.jobs.push_back(j);
    note(w,q.buyer+" 确认 "+q.product+" × "+to_string(j.units)+"，等待"+q.work+ref(j));
}
void complete(World& w,Unit& u,Job& j) {
    ++w.completed; ++w.dailyJobs; ++u.delivered;
    if(!j.starter && u.mandated==j.mandated) u.specialistDone=true;
    j.hold=0;
    recordSale(u,j);
    if(!j.starter && (j.kind==Research || j.kind==Software)) {
        auto& p=localPath(w,u.city);
        p.innovation+=1+u.skill;
        if(j.kind==Research) ++p.influence;
    }
    note(w, std::string(j.starter?route(j.kind).starter:route(j.kind).product)+" 已交付"+ref(j));
    if(u.delivered==1) note(w,operatingLimits(w,u).ownerOnly()?
        "首笔业务已完成。执照限业主亲营，请核对库存与回款，按客流安排下一批进货。":
        "首笔业务已完成。招聘同事后可分岗位授权，也可继续亲自操作。");
}
void invoice(World& w,Unit& u,Job& j) {
    if(j.output!=j.units) {
        j.gross=ratio(j.gross,j.output,j.units);
        if(j.foreign) j.foreign=ratio(j.foreign,j.output,j.units);
        note(w,"实际产出 "+to_string(j.output)+"，收入按交付数量计算。");
    }
    pay(w,u.id,j.id,Materials,Work,j.cost,"完成交付，结转实际成本");
    pay(w,u.id,j.id,Advances,Sales,j.advance,"预收转为已交付收入");
    const Amount value=outstanding(j);
    pay(w,u.id,j.id,Receivables,Sales,value,"客户验收，形成应收");
    if(j.client) actor(w,j.client).book.post(Work,Payables,value);
    j.stage=Stage::Invoiced;
    j.due=w.now+Tick(j.term)*Day;
    if(j.foreign && j.advance) j.foreign=ratio(j.foreign,value,j.gross);
    complete(w,u,j);
    if(!j.term && !contractBlock(w,j).empty())
        notice(w,"货款待结算，原账保留"+ref(j)+"　"+contractBlock(w,j),j.id);
    else if(!j.term) collect(w,u,j,Op::Collect);
    else note(w,"应收 "+cash(w,value)+"，到期 "+stamp(j.due));
    if(j.fee) settleCost(w,u.id,Operations,j.fee,"履约、渠道及运输结算");
}
void collect(World& w,Unit& u,Job& j,Op op) {
    if(!j.starter && j.kind==Bank) {resolveLoan(w,u,j,op);return;}
    require(j.stage==Stage::Invoiced || j.stage==Stage::Overdue,"该笔尚未形成到期应收");
    if(op==Op::Extend) {
        require(j.stage==Stage::Overdue && j.extensions<2,"只能对逾期款有限展期");
        ++j.extensions;j.chance/=2;j.due=w.now+7*Day;j.stage=Stage::Invoiced;
        return;
    }
    require(w.now>=j.due,"尚未到收款日 "+stamp(j.due));
    if(!j.starter && j.kind==Broker) {
        require(op==Op::Collect,"保险佣金到期自动结算");
        financeEvent(w,u,j);
        return;
    }
    const Amount face=outstanding(j);
    auto* customer=j.client ? &actor(w,j.client):nullptr;
    const bool recovery=j.stage==Stage::Overdue;
    const auto delayed=mix(w.spec.seed^0x34b3u,j.id,unsigned(j.due/Day))%10000<unsigned(j.chance);
    if(customer && !recovery && op!=Op::WriteOff && (customer->insolvent || customer->book.cash()<face || delayed)) {
        j.stage=Stage::Overdue;
        ++u.late;
        notice(w,"客户未能如期付款，选择催收、展期或核销"+ref(j),j.id);
        return;
    }
    Amount collected=op==Op::WriteOff?0:recovery?
        std::min(customer?customer->book.cash():face,ratio(face,10000-j.lgd,10000)):face;
    if(customer) {
        debtorPays(*customer,collected);
        customer->book.post(Payables,OtherIncome,face-collected);
    }
    const Amount realized=convertReceipt(w,u,j,collected);
    pay(w,u.id,j.id,Cash,Receivables,collected,"客户付款");
    if(realized>collected) pay(w,u.id,j.id,Cash,FxDifference,realized-collected,"结汇收益");
    if(realized<collected) pay(w,u.id,j.id,FxDifference,Cash,collected-realized,"结汇损失");
    pay(w,u.id,j.id,CreditLoss,Receivables,face-collected,"减免及坏账损失");
    j.received=realized+j.advance;
    recognizeCustomer(w,u,j,j.received);
    releaseReservation(w,j);
    const bool continueService=!j.starter && (recurring(j.kind) || j.kind==Research || j.kind==Media);
    j.stage=continueService && !recovery && op!=Op::WriteOff?Stage::Active:Stage::Completed;
    if(j.stage==Stage::Active) j.due=w.now+30*Day;
    note(w,"实收 "+cash(w,realized)+ref(j)+(realized!=collected?"，含汇兑差额":""));
}
void handleJob(World& w,Unit& u,Job& j,Op op,bool manager) {
    require(j.site==u.id && j.stage!=Stage::Completed,"业务不属于该网点或已完成");
    clearAttention(w,j.id);
    j.delegated=manager;
    switch(op) {
        case Op::Start:
            require(j.stage==Stage::Accepted,"请先确认客户需求，已开工的业务不能重复开始");
            beginWork(w,u,j);
            break;
        case Op::Deliver:
            require(j.stage==Stage::Ready,"业务尚未准备好，查看进度或快进");
            handover(w,u,j);
            break;
        case Op::Fix: {
            require(j.stage==Stage::Review,"该业务不需要返工");
            const auto extra=std::max<Amount>(1,j.cost/5);
            pay(w,u.id,j.id,Work,Cash,extra,"补救与返工支出");
            j.cost+=extra;
            ++j.extensions;
            j.due=finishAt(w.now,std::max<Tick>(4,j.duration/4),j.kind,j.starter,j.shift);
            j.stage=Stage::Working;
            if(j.shift) u.overtime=std::max(u.overtime,u.staff);
            break;
        }
        case Op::Cancel: {
            require(j.stage==Stage::Accepted || j.stage==Stage::Working || j.stage==Stage::Review ||
                    j.stage==Stage::Ready ||
                    ((j.stage==Stage::Inbound || j.stage==Stage::Transit) &&
                     j.due<=w.now && !contractBlock(w,j).empty()),"仅能取消尚未交货或到期未获放行的业务");
            if(j.stage!=Stage::Accepted) pay(w,u.id,j.id,Materials,Work,j.cost,"取消业务，在制成本转损失");
            const Amount refund=std::min(j.advance,w.book.cash()),unpaid=j.advance-refund;
            pay(w,u.id,j.id,Advances,Cash,refund,"退还预付款");
            if(unpaid) {
                pay(w,u.id,j.id,Advances,Payables,unpaid,"未付退款转为应付");
                logArrears(w,u.id,j.client,unpaid);
            }
            if(j.client && j.advance) {
                auto& buyer=actor(w,j.client).book;
                buyer.post(Cash,Work,refund);buyer.post(Receivables,Work,unpaid);
            }
            releaseReservation(w,j);
            u.loyalty=std::max(0,u.loyalty-6); w.credit=std::max(0,w.credit-3);
            j.stage=Stage::Completed;
            break;
        }
        case Op::Extend: case Op::WriteOff: case Op::Collect:
            require(j.stage==Stage::Overdue || ((op==Op::Collect ||
                    (op==Op::WriteOff && !contractBlock(w,j).empty())) && j.stage==Stage::Invoiced),
                    "该操作仅适用于到期账款");
            collect(w,u,j,op); break;
        default: throw std::invalid_argument("无效履约动作");
    }
}
void onEvent(World& w,Unit& u,Job& j) {
    // Retain the original due time and the carrying amount. A later legal
    // opening permits processing at the next boundary. No repeated alerts.
    if(j.stage==Stage::Transit || j.stage==Stage::Inbound || j.stage==Stage::Invoiced) {
        const auto gap=contractBlock(w,j);
        if(!gap.empty()) {
            if(j.due==w.now) notice(w,(j.stage==Stage::Invoiced?"原应收待结算":"原货物待放行")+
                                    ref(j)+"　"+gap,j.id);
            return;
        }
    }
    switch(j.stage) {
        case Stage::Inbound:
            pay(w,u.id,j.id,Inventory,Work,j.cost,"在途货物到库");
            receiveStock(u,w.now,j.quality,j.units,j.cost);
            j.stage=Stage::Completed;
            note(w,"已到货 "+to_string(j.units)+"，可以备货开工。");
            break;
        case Stage::Working: finishWork(w,u,j); break;
        case Stage::Transit: invoice(w,u,j); break;
        case Stage::Invoiced: collect(w,u,j,Op::Collect); break;
        case Stage::Active:
            if(financial(j.kind)) financeEvent(w,u,j); else renew(w,u,j);
            break;
        default: break;
    }
}
void expireOrders(World& w) {
    for(auto& j:w.jobs) if(j.deadline && j.deadline<=w.now && beforeDelivery(j.stage)) {
        if(!contractBlock(w,j).empty()) continue;
        auto& u=unit(w,j.site);
        const auto label=productName(u)+ref(j)+" 超过交付期限，已取消"+
            (j.advance?"，应退 "+cash(w,j.advance):"")+"。信用与复购意愿下降。";
        handleJob(w,u,j,Op::Cancel,false);
        ++u.late;notice(w,label);
    }
}
void compact(World& w) {
    w.jobs.erase(std::remove_if(w.jobs.begin(),w.jobs.end(),[](const Job& j) {
        return j.stage==Stage::Completed;
    }),w.jobs.end());
}
} // namespace engine
} // namespace world
