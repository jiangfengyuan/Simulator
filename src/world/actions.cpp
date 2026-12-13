#include "engine.hpp"

namespace world {
using namespace engine;
namespace engine {
namespace {
void maySpend(const World& w,const Unit& u,Amount amount,bool manager,Amount linked=0) {
    if(!manager || !amount) return;
    require(amount+u.spent<=u.budget,"超过网点当日授权预算，请亲自审批或调整授权");
    require(availableCapital(w)+std::min(amount,linked)>=u.reserve+amount,"操作会触及保留资金，等待本人决定");
}
void purchase(World& w,Unit& u,const Command& c,bool manager) {
    require(needsStock(u),"该业务按服务、设备或工时结算，无需采购库存");
    const bool alternate=c.option==1;
    const bool credit=c.op==Op::CreditBuy;
    const bool importing=u.kind==Retail && u.partner && !alternate;
    require(c.value>0 && c.value<=10000 && u.stock+c.value<=1000000,"每次采购 1 至 10,000，库存上限 100 万");
    if(importing) need(tradeStatus(u.city,u.partner,w.now,u.kind));
    const Amount cost=stockPrice(w,u.id,alternate)*c.value;
    const int vendor=alternate?0:firmId(importing?u.partner:u.city,0);
    const int amount=int(c.value);
    if(credit) {
        require(!alternate && !manager && w.credit>=50,"备选渠道或信用不足时只能现购");
        require(w.bills.size()<512 && cost-w.book.get(Payables)<=w.book.equity()/2,"赊购总额超过净资产的一半");
    } else require(w.book.cash()+w.book.get(Deposits)/5>=cost,"扣除存款准备后现金不足，请减少数量或申请赊购");
    maySpend(w,u,cost,manager);
    if(importing) require(w.jobs.size()<MaxOpenJobs && w.nextJob<1000000000,"在途业务达到上限");
    if(vendor) supply(actor(w,vendor),amount,cost,credit);
    if(credit) w.bills.push_back({u.id,vendor,w.now+14*Day,cost});
    pay(w,u.id,0,importing?Work:Inventory,credit?Payables:Cash,cost,importing?"跨境采购，含运费及关税":credit?"赊购入库":"采购入库");
    if(importing) {
        Job inbound;
        inbound.site=u.id; inbound.id=w.nextJob++; inbound.stage=Stage::Inbound;
        inbound.kind=u.kind; inbound.cost=cost; inbound.units=amount; inbound.signedAt=w.now;
        inbound.quality=u.quality;
        inbound.partner=u.partner;
        inbound.due=w.now+4*border(u.city,u.partner,w.now,u.kind,pathAt(w,u.city)).transitHours;
        w.jobs.push_back(inbound);
        note(w,"货物在途，预计 "+stamp(inbound.due)+" 入库。");
    } else receiveStock(u,w.now,u.quality,amount,cost);
}
void transfer(World& w,Unit& u,const Command& c) {
    auto& source=unit(w,c.target);
    require(trading(source) && !source.tradeReview,"调出网点已停业或待核查");
    need(operationBlock(w,source));
    require(source.kind==u.kind && source.id!=u.id && needsStock(u),"请选择同业的另一个供货网点");
    require(c.value>0 && source.stock>=c.value,"调出网点库存不足");
    require(w.jobs.size()<MaxOpenJobs && w.nextJob<1000000000,"在途业务达到上限");
    if(!sameMarket(u.city,source.city,w.now)) {
        need(chronicle::denial(chronicle::evaluate(source.city,u.city,w.now,u.kind,chronicle::Action::Goods)));
        need(chronicle::denial(chronicle::evaluate(source.city,u.city,w.now,u.kind,chronicle::Action::Fx)));
    }
    const Amount cost=existingCost(source,0,int(c.value));
    auto b=u.kind==Retail ? border(u.city,source.city,w.now,u.kind,pathAt(w,u.city)):
                            border(source.city,u.city,w.now,u.kind,pathAt(w,source.city));
    std::array<int,3> lots{};
    for(const auto& batch:source.lots) lots[batch.grade]+=batch.units;
    int remaining=int(c.value),records=0;
    for(auto& n:lots) {
        n=std::min(remaining,n);remaining-=n;
        if(n) ++records;
    }
    require(!remaining && w.jobs.size()+records<=MaxOpenJobs && w.nextJob<=1000000000-records,
            "调拨批次或在途业务超限");
    pay(w,u.id,0,Operations,Cash,ratio(cost,b.duty+b.fee+std::min(2500,2*b.transitHours),10000),"调拨运费和关税");
    for(int g=0;g<3;++g) if(lots[g]) {
        Job j;
        j.id=w.nextJob++;j.site=u.id;j.kind=u.kind;j.signedAt=w.now;
        j.partner=source.city;j.units=lots[g];j.stage=Stage::Inbound;j.quality=g;
        j.due=w.now+std::max(1,4*b.transitHours);j.cost=takeStock(source,g,j.units);
        pay(w,u.id,j.id,Work,Inventory,j.cost,"内部调拨，保留原品质及成本");
        w.jobs.push_back(j);
    }
}
}
std::string perform(World& w,const Command& c,bool manager) {
    require(!w.bankrupt || c.op==Op::Restart,"已清算，请选择再创业");
    require(c.value>=0 && c.value<=MaxAmount,"数量或金额超出范围");
    auto& u=unit(w,c.site);
    checkAction(w,c,u);
    const bool reviewingPolicy=!manager && !w.attentionJob && u.notified &&
        w.attention.find(policyNotice(u.id))==0;
    const auto m=localMarket(w,u);
    const int k=u.kind;
    const Amount day=m.wage+m.rent;
    Amount spend=0;
    const int n=int(std::min<Amount>(100000001,c.value));
    const auto current=productName(u);
    std::string effect;
    switch(c.op) {
        case Op::Buy: case Op::CreditBuy:
            if(manager) spend=stockPrice(w,u.id,c.option==1)*c.value;
            purchase(w,u,c,manager);
            effect=(u.kind==Retail && u.partner && !c.option?"跨境在途 ":"备货 ")+to_string(n)+" "+route(k).unit+
                (c.op==Op::CreditBuy?"，14 天到账期":"，采购计入存货成本");
            break;
        case Op::Transfer:
            transfer(w,u,c); effect="集团内按成本调拨，不重复计算销售收入"; break;
        case Op::Accept:
            accept(w,u,n,manager);
            effect="客户已确认，下一步请点「"+actionName(w,w.jobs.back())+"」";
            break;
        case Op::Pass: {
            require(k==Bank && !starting(u) && w.now%Day>=32 && w.now%Day<80 &&
                    w.now>=u.stopUntil && quote(w,u.id).available>0,"当前没有可跳过的贷款申请");
            ++u.customers[u.segment].served;++u.demandUsed;
            effect="已婉拒本份申请，今天不会再出现。";break;
        }
        case Op::Start: case Op::Deliver: case Op::Fix: case Op::Collect:
        case Op::WriteOff: case Op::Extend: case Op::Cancel: {
            auto& j=active(w,c.target);
            if(j.stage==Stage::Accepted && !stockBased(j.kind)) spend=j.cost;
            if(j.stage==Stage::Ready) spend=j.fee+(k==Bank && !j.mandated?j.principal:0);
            const bool handover=manager && c.op==Op::Deliver;
            const auto freeBefore=handover?availableCapital(w):0;
            // An advance belongs to this booking. Starting it may consume
            // that advance. On delivery test the net result, including cash
            // actually received, inside the manager's atomic transaction.
            if(handover) require(!spend || spend+u.spent<=u.budget,"交付费用超过当日授权预算，请调整授权");
            else maySpend(w,u,spend,manager,c.op==Op::Start?j.advance:0);
            handleJob(w,u,j,c.op,manager);
            if(handover && spend)
                require(availableCapital(w)>=std::min(u.reserve,freeBefore),"交付后将触及保留资金，等待本人决定");
            effect=current+" · "+stageName(j.stage);
            if(j.stage!=Stage::Completed && j.due>w.now) effect+=" · "+stamp(j.due);
            if(j.stage==Stage::Completed) effect+=" · 实收 "+cash(w,j.received);
            break;
        }
        case Op::Price:
            require(n>=50 && n<=180,"价格可设为市场参照价的 50% 至 180%");
            require(k!=Bank || starting(u),"申请金额由客户提出。请调整年利率、期限或筛选标准。");
            u.price=n; effect="报价调整到 "+to_string(n)+"%，仅影响新业务"; break;
        case Op::Segment:
            require(n<=2,"请选择大众、价格敏感或品质优先客群");
            u.segment=n; effect="客群已调整，重新估算需求";break;
        case Op::PositionWithReserve:
            require(reviewingPolicy && !financial(k) && c.value>=3*dailyCost(w) && c.value<u.reserve,
                    "经营条件已变，请重新核对方案和现金底线");
            effect=position(w,u,c.option)+"，现金底线 "+cash(w,u.reserve)+" → "+cash(w,c.value);
            u.reserve=c.value;
            break;
        case Op::Position:
            effect=position(w,u,n)+"。只调整未来报价，既有合同及库存不变";break;
        case Op::Quality:
            require(n<=2,"质量档位无效");
            u.quality=n;effect="已调整品质档位和以后采购成本";break;
        case Op::Channel:
            require(n<=1,"渠道无效");
            require(n==0 || date(w.now).year>=1995-pathAt(w,u.city).techYears,"当前年代还不能开设线上渠道");
            u.channel=n;
            effect=n?"拓展线上渠道，按本企业新签业务的预计收入收取 5% 渠道费":"仅使用线下渠道";break;
        case Op::Promote:
            require(c.value>0 && c.value<=day*100,"推广支出需为正且不超过 100 日基础费用");
            pay(w,u.id,0,Advertising,Cash,c.value,"七日推广");
            addCampaign(u,w.now+7*Day,u.segment,c.value);
            effect="本次推广面向当前客群，七天内逐日衰减，到期 "+stamp(w.now+7*Day);break;
        case Op::Hire:
            require(u.staff<40,"单个网点已达到 40 人");
            pay(w,u.id,0,Operations,Cash,ratio(m.wage,180-m.talent,100),"招聘及到岗成本");
            ++u.staff;++localPath(w,u.city).jobs;effect="新增员工 1 人，每日基本工资 "+cash(w,m.wage);break;
        case Op::Release:
            require(u.staff>1,"至少保留一名负责人");
            { Unit after=u; --after.staff;
              require(capacity(after)>=staffing(w,u.id),"请先交付占用该员工的在制业务");
              const int limit=clientCapacity(after);
              require(!limit || clientsInService(w,u.id)<=limit,"减员后无法服务已签约客户，需等合同结束或先扩容"); }
            pay(w,u.id,0,Operations,Cash,m.wage*3,"员工离职结算");
            u.payrollStaff=std::max(u.payrollStaff,u.staff);
            --u.staff; --localPath(w,u.city).jobs;
            if(u.staff==1) u.authorized=0;
            effect="减少一个岗位，保留已发生的经营费用"; break;
        case Op::Train:
            require(u.skill<8,"已达最高技能等级");
            pay(w,u.id,0,Operations,Cash,m.wage*(u.skill+1)*2,"培训与资质准备");
            ++u.skill; effect="员工技能升至 "+to_string(u.skill)+" 级"; break;
        case Op::Shift:
            require(n<=1,"班次无效");
            { Unit after=u; after.shift=n;
              require(capacity(after)>=staffing(w,u.id),"请先交付占用加班工位的业务"); }
            u.shift=n;
            effect=n?"增设加班班次，工资增加 25%，部分业务的返工风险上升":"恢复普通班次";break;
        case Op::MineLine:
        case Op::Equipment: {
            require(w.now>=w.restrictedUntil,"重组期内不可扩张");
            require(c.op!=Op::MineLine || k==Mine,"仅矿企可以增加采掘线");
            if(k==Mine) {
                require(u.licensed,"请先取得矿料自营资格");
                if(c.op==Op::Equipment) {
                    // Exploration replaces depleted reserves. A mine need not buy
                    // another processing line each time it leases a new deposit.
                    require(u.resource<=100000000-120,"储量已达上限");
                    pay(w,u.id,0,Operations,Cash,day*6,"矿区勘探与测绘");
                    u.resource+=120;
                    effect="完成勘探，新增 120 吨可采储量，采掘能力不变";
                    break;
                }
            }
            require(u.equipment<32,"设备容量已满");
            const auto cost=day*(4+u.equipment*2);
            const char* item=k==Mine?"增加采掘线":route(k).lever;
            pay(w,u.id,0,world::Equipment,Cash,cost,item);
            u.assetValue+=cost;
            ++u.equipment;
            if(k==Research || k==Software) {auto& p=localPath(w,u.city);p.innovation+=10;p.influence+=2;}
            effect=std::string(item)+"，设备按月计提折旧";break;
        }
        case Op::Delegate:
            require(n<=ManageAll,"授权范围无效");
            require(!n || u.staff>1,"先招聘一名员工");
            require(!n || u.delivered>0,"先亲自交付一笔业务");
            require(!n || !highBarrier(k) || starting(u) || u.specialistDone,
                    "取得资格后先亲自办理专营业务");
            u.authorized=n;u.lastManaged=0;u.notified=0;
            effect=n?"员工按岗位、每日预算和现金底线工作，仍可随时亲自办理":"已收回全部经营授权";break;
        case Op::Budget:
            u.budget=c.value;effect="员工每日支出上限 "+cash(w,u.budget)+"，确认后持续生效";break;
        case Op::Reserve:
            u.reserve=c.value;effect="授权保留现金 "+cash(w,u.reserve);break;
        case Op::MinimumMargin:
            require(n<=10000,"最低贡献率应在 0% 至 100% 之间");
            u.minMargin=n;effect="员工新签业务最低贡献率 "+pct(n);break;
        case Op::RiskLimit:
            require(n<=10000,"逾期概率上限应在 0% 至 100% 之间");
            u.riskLimit=n;effect="员工可办理的贷款逾期概率上限 "+pct(n);break;
        case Op::Terms:
            require(k==Bank && c.value>=50 && c.value<=3600 && (c.option==15 || c.option==30 || c.option==90 || c.option==180),
                    "贷款需设置 0.5% 至 36% 年利率及 15、30、90 或 180 天期限");
            u.rate=n;u.term=c.option;effect="新贷款期限 "+to_string(c.option)+" 天，年利率 "+pct(n);break;
        case Op::Risk:
            require(financial(k) && n<=2,"请选择审慎、均衡或进取策略");
            u.risk=n;effect="风险策略只影响新业务";break;
        case Op::Rename:
            require(!c.text.empty() && readable(c.text,96),"名称需为有效单行文字，最长 96 字节");
            w.spec.name=c.text;effect="更名为 "+c.text;break;
        case Op::Acknowledge: clearAttention(w,0);effect="已知悉提示";break;
        case Op::Withdraw: case Op::Arrange: case Op::Relocate: return respond(w,c);
        case Op::Joint: case Op::Divest: case Op::Remit: case Op::Reinvest: return partnership(w,c);
        default: return corporate(w,c);
    }
    if(manager) u.spent+=spend;
    else if(u.authorized && (c.op==Op::Budget || c.op==Op::Reserve || c.op==Op::MinimumMargin ||
             c.op==Op::RiskLimit || c.op==Op::Price || c.op==Op::Risk || c.op==Op::Position || c.op==Op::PositionWithReserve ||
             c.op==Op::Segment || c.op==Op::Quality || c.op==Op::Terms || c.op==Op::Channel)) {
        u.lastManaged=0;u.notified=0; // re-evaluate the revised policy at the next quarter hour
    }
    if(reviewingPolicy && !u.notified) clearAttention(w,0);
    return effect;
}
} // namespace engine

namespace {
std::string executeAction(World& w,const Command& c,bool growth) {
    const auto before=w.book.cash();
    const auto budget=growth?freeForGrowth(w):Amount(0);
    const auto result=perform(w,c,false);
    if(growth) {
        require(!overdueBalance(w),"请先解决逾期账款");
        require(before-w.book.cash()<=budget,
                "保留客户预付、履约资金及七日开支后，可用于扩张 "+cash(w,budget));
    }
    // Operating obligations may force a liquidity shortfall. Voluntary
    // expansion or spending cannot consume the deposit liquidity buffer.
    if(w.book.get(Deposits)<0 && w.book.cash()<before &&
       c.op!=Op::ReturnDeposit && c.op!=Op::Deliver && c.op!=Op::Cancel &&
       c.op!=Op::Repay && c.op!=Op::Liquidate)
        require(w.book.cash()>=-w.book.get(Deposits)/5,"须为客户存款保留 20% 流动资金");
    compact(w);
    if(!w.bankrupt) distribute(w);
    if(c.op!=Op::Acknowledge) note(w,result);
    return result;
}
}
std::string engine::executeDraft(World& w,const Command& c) {
    const bool growth=c.op==Op::Branch || c.op==Op::Acquire || c.op==Op::Invest ||
        c.op==Op::Joint || c.op==Op::Relocate || c.op==Op::Reinvest;
    const bool optional=c.op==Op::Promote || c.op==Op::Hire || c.op==Op::Train ||
        c.op==Op::Equipment || c.op==Op::MineLine || c.op==Op::Deposit || c.op==Op::Mandate || c.op==Op::Licence;
    if(optional && overdueBalance(w)) throw std::invalid_argument("请先解决逾期账款");
    const auto before=w.book.cash(),available=availableCapital(w);
    const bool protectedFunds=w.book.get(Advances)<0;
    Amount linked=0;
    if(protectedFunds && c.op==Op::Buy) {
        const auto& u=unit(w,c.site);
        linked=linkedPurchase(w,u,c.option==1);
    }
    if(protectedFunds && (c.op==Op::Start || c.op==Op::Fix)) {
        const auto* j=job(w,c.target);
        if(j && j->site==c.site) linked=std::max<Amount>(0,j->advance-(c.op==Op::Fix?j->cost:0));
    }
    auto result=executeAction(w,c,growth);
    if(protectedFunds && (optional || c.op==Op::Buy || c.op==Op::Transfer || c.op==Op::Start ||
       c.op==Op::Fix) && before-w.book.cash()>available+linked)
        throw std::invalid_argument("客户预付款须用于对应合同的履约或退款");
    return result;
}
std::string execute(World& w,const Command& c) {
    World draft=w;
    auto result=engine::executeDraft(draft,c);
    w=std::move(draft);
    return result;
}
} // namespace world
