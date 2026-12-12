#include "group.hpp"
#include <algorithm>
#include <iterator>
#include <locale>
#include <sstream>
#include <utility>

namespace group {
namespace {
void commitTrial(State& state, State&& trial) {
    // Only borrow, resource and order can run here. Their ledger and audit
    // entries are appended in order, leaving earlier approvals intact.
    static_cast<Operations&>(state) = std::move(trial);
    state.ledger.insert(state.ledger.end(), std::make_move_iterator(trial.ledger.begin()),
                        std::make_move_iterator(trial.ledger.end()));
    state.audit.insert(state.audit.end(), std::make_move_iterator(trial.audit.begin()),
                       std::make_move_iterator(trial.audit.end()));
}

struct Plan {
    std::vector<Proposal> steps;
    std::string signature, reason, alternative;
    Money score = 0, excess = 0;
};
Command action(int unit, const char* verb, Money amount = 0) {
    Command c;
    c.company = unit; c.verb = verb; c.amount = amount;
    return c;
}
bool enabled(const Policy& p) { return p.orders || p.resources || p.finance; }
std::vector<int> schedule(const State& s) {
    std::vector<const Company*> units;
    for (const auto& u : s.companies)
        if (enabled(u.policy) && (u.id == 1 || stake(s,u.id) > 50)) units.push_back(&u);
    std::sort(units.begin(),units.end(),[](const Company* a, const Company* b) {
        return a->policy.priority != b->policy.priority ? a->policy.priority < b->policy.priority : a->id < b->id;
    });
    std::vector<int> ids;
    for (const Company* u : units) ids.push_back(u->id);
    return ids;
}
Plan declined(std::string reason) {
    Plan p; p.reason = std::move(reason); p.alternative = "保留现金与产能，等待下周或手动调整授权。"; return p;
}
std::string key(const Plan& plan, const Quote& q) {
    // Include material terms even when the order's immediate cash delta is unchanged.
    std::ostringstream os;
    os.imbue(std::locale::classic());
    os << "p1|" << q.cost << ',' << q.gross << ',' << q.advance << ',' << q.deliverWeek << ',' << q.due;
    for (const auto& p : plan.steps) {
        const auto& c = p.command;
        os << '|' << c.company << ',' << c.verb << ',' << c.arg << ',' << c.amount << ','
           << c.terms.units << ',' << c.terms.price << ',' << c.terms.advance << ',' << c.terms.delivery
           << ',' << p.expected;
    }
    return os.str();
}
Plan orderPlan(const State& s, const Company& u, bool rush) {
    Command order = action(u.id,"order");
    order.arg = rush ? "rush" : "standard";
    Quote q = quote(s,order);
    if (q.cost <= 0 || q.needed <= 0) return declined(q.reason.empty() ? "没有可用订单。" : q.reason);
    int shortfall = std::max(0,q.needed - q.available);
    if (shortfall && !u.policy.resources) return declined("现有资源不足，未授权采购。");
    if (100LL * q.needed > static_cast<long long>(q.available + shortfall) * u.policy.capacity)
        return declined("该单占用资源超过授权产能比例。");

    const auto data = sim::industryProfile(u.sector);
    const Money purchase = shortfall * static_cast<Money>(q.resource == Resource::Stock ? data.outlay / 4 : data.overhead);
    // Purchased inventory reduces the later contract outlay. Price the final
    // resource configuration via the same engine before sizing the credit line.
    if (shortfall) {
        State supplied = s.operationsOnly();
        for (auto& cu : supplied.companies) if (cu.id == u.id) {
            if (q.resource == Resource::Stock) cu.stock += shortfall;
            else cu.capacity += shortfall;
            break;
        }
        q = quote(supplied,order);
    }
    // Bound gross commitments; an advance or external borrowing never enlarges the spending ceiling.
    const Money committed = committedCash(s,u.id);
    const Money required = committed + u.policy.reserve + purchase + std::max<Money>(0,q.cost - q.advance);
    const Money loan = std::max<Money>(0,required - usable(s,u.id));
    if (loan && !u.policy.finance) return declined("签约后不能保留要求的现金，且未授权借款。");

    State trial = s.operationsOnly();
    Plan p;
    p.excess=std::max<Money>(0,std::max(purchase+q.cost,loan)-u.policy.limit);
    auto add = [&](const Command& c, const std::string& reason, std::string& rejection) -> bool {
        const Money before = usable(trial,u.id);
        if (!managerApply(trial,c,rejection)) return false;
        p.steps.push_back({c,reason,"",usable(trial,u.id)-before});
        return true;
    };
    std::string error;
    if (loan && !add(action(u.id,"borrow",loan),"只筹集采购、垫资和现金保留额所缺的资金。",error)) return declined(error);
    if (shortfall && !add(action(u.id,"resource",shortfall),"补足本单所缺资源，不建立额外库存或产能。",error)) return declined(error);
    q = quote(trial,order);
    if (!q.accepted) return declined(q.reason);
    if (!add(order,"合同金额 " + std::to_string(q.gross) + " 元，预付 " +
             std::to_string(q.advance) + " 元，第 " + std::to_string(q.due) + " 周应收余款。",error)) return declined(error);
    if (usable(trial,u.id) - committed < u.policy.reserve) return declined("扣除未付供应商账单后现金低于经理保留额。");
    // Compare margin after all new purchases and this week's interest on new loans.
    p.score = q.gross - q.cost - purchase - (loan + 99) / 100;
    if (p.score <= 0) return declined("预估合同毛利不足以覆盖本次采购和新增贷款首周利息。");
    p.steps.back().reason += "扣除签单垫款、本次采购和新增贷款首周利息，预计贡献 " +
        std::to_string(p.score) + " 元（未扣全公司运营费）。";
    for (auto& step:p.steps) {
        step.needsApproval = u.policy.approval || p.excess>0;
        if (p.excess>0)
            step.reason += " 本案总支出 " + std::to_string(purchase+q.cost) + " 元，新增贷款 " +
                std::to_string(loan) + " 元，超出经理单项额度 " + std::to_string(u.policy.limit) +
                " 元，需要逐案批准。";
    }
    p.signature = key(p,q);
    return p;
}
Plan restockPlan(const State& s, const Company& u) {
    if (resourceType(u.sector) != Resource::Stock)
        return declined("该业务使用设备或工时。单独授权采购时不自动扩建产能，可手动指定扩建。");
    constexpr int target = 2;
    const int missing = target - u.stock;
    if (missing <= 0) return declined("现有库存已达到 2 单位安全库存，本周无需补货。");
    const Money committed = committedCash(s,u.id);
    const Money available = usable(s,u.id);
    std::string rejection;
    // Try the full shortfall, then buy the largest smaller lot the company
    // can fund after open supplier invoices and the manager's cash reserve.
    for (int quantity=missing;quantity>=1;--quantity) {
        State trial=s.operationsOnly();
        const auto c=action(u.id,"resource",quantity);
        if (!managerApply(trial,c,rejection)) continue; // includes the hard weekly budget
        const Money after=usable(trial,u.id);
        if (after - committed < u.policy.reserve) {
            rejection="扣除未付供应商账单及授权现金保留额后，可用资金不足。";
            continue;
        }
        const Money cost=available-after;
        Plan p;
        p.reason="现有库存 "+std::to_string(u.stock)+" 单位，安全库存目标 2。现金采购 "+
            std::to_string(quantity)+" 单位，支出 "+std::to_string(cost)+" 元。";
        if (quantity<missing) p.reason+=" 本周可用资金或周预算只允许部分补货。";
        p.excess=std::max<Money>(0,cost-u.policy.limit);
        if (p.excess>0) p.reason+=" 超出经理单项额度 "+std::to_string(u.policy.limit)+" 元，需要逐案批准。";
        p.alternative="暂缓采购可保留现金，库存会继续低于目标。签约权由玩家保留。";
        p.steps.push_back({c,p.reason,p.alternative,-cost,u.policy.approval || p.excess>0});
        p.signature="restock2|"+std::to_string(u.stock)+"|"+key(p,Quote{});
        return p;
    }
    return declined("安全库存不足，无法以现金采购 1 单位。"+rejection);
}
Plan plan(const State& s, int id) {
    const Company* u = find(s,id);
    if (!u || s.ended || !enabled(u->policy) || (id != 1 && stake(s,id) <= 50))
        return declined("没有本周经营授权。");
    if (!u->policy.orders) {
        if (u->policy.resources) return restockPlan(s,*u);
        return declined("仅授权融资，未授权接单或采购，没有待执行的资金用途，不会借款。");
    }
    if (u->ordered) return declined("本周已经签单。");
    auto regular = orderPlan(s,*u,false), rush = orderPlan(s,*u,true);
    if (regular.steps.empty() && rush.steps.empty())
        return declined("普通单：" + regular.reason + " 加急单：" + rush.reason);
    const bool takeRush = regular.steps.empty() || (!rush.steps.empty() &&
        (rush.excess<regular.excess || (rush.excess==regular.excess && rush.score>regular.score)));
    const auto& other = takeRush ? regular : rush;
    Plan winner = takeRush ? std::move(rush) : std::move(regular);
    winner.alternative = std::string(takeRush ? "未选普通单。" : "未选加急单。") +
        (other.steps.empty() ? other.reason : "扣除本次采购及新增贷款首周利息后预计收益 " + std::to_string(other.score) + " 元。");
    for (auto& step : winner.steps) step.alternative = winner.alternative;
    return winner;
}
void log(State& s,int id,const std::string& act,const std::string& status,const std::string& reason,
         const std::string& alternative,Money expected = 0,Money actual = 0) {
    s.audit.push_back({s.week,id,"manager",act,status,reason,alternative,expected,actual});
}
const Audit* approval(const State& s, int id) {
    for (auto it = s.audit.rbegin(); it != s.audit.rend(); ++it)
        if (it->week == s.week && it->unit == id && it->actor == "player" &&
            it->action == "approve" && it->status == "approved") return &*it;
    return nullptr;
}
} // namespace

std::string planSignature(const State& s, int unit) { return plan(s,unit).signature; }

std::vector<Proposal> proposals(const State& s) {
    std::vector<Proposal> output;
    if (s.ended) return output;
    for (int id : schedule(s)) {
        Plan p = plan(s,id);
        if (p.steps.empty()) output.push_back({action(id,"hold"),p.reason,p.alternative,0});
        else output.insert(output.end(),p.steps.begin(),p.steps.end());
    }
    return output;
}

void runManagers(State& s) {
    if (s.ended) return;
    for (int id : schedule(s)) {
        const Company& u = *find(s,id);
        if (u.dismissed) { log(s,id,"hold","dismissed","玩家已驳回本周提案。","本周保留资金和资源。"); continue; }
        Plan p = plan(s,id); // prior units may already have used shared cash
        if (p.steps.empty()) { log(s,id,"hold","skipped",p.reason,p.alternative); continue; }
        const Audit* a = u.approved && p.steps.front().needsApproval ? approval(s,id) : nullptr;
        if (p.steps.front().needsApproval && (!u.approved || !a || a->alternative != p.signature)) {
            const bool changed = u.approved && a && a->alternative != p.signature;
            for (const auto& decision : p.steps)
                log(s,id,decision.command.verb,"skipped",
                    std::string(changed ? "资金或报价变化，计划需重新批准。" : "本周方案尚未批准。") + decision.reason,
                    decision.alternative,decision.expected);
            continue;
        }
        State candidate = s.operationsOnly();
        bool committed = true;
        for (const auto& step : p.steps) {
            const Money before = usable(candidate,id);
            std::string why;
            if (!managerApply(candidate,step.command,why)) {
                log(s,id,step.command.verb,"skipped","整套方案已撤回：" + why,step.alternative,step.expected);
                committed = false;
                break;
            }
            log(candidate,id,step.command.verb,"executed",step.reason,step.alternative,step.expected,
                usable(candidate,id)-before);
            if (step.command.verb=="order") candidate.audit.back().contract=candidate.contracts.back().id;
        }
        if (committed) commitTrial(s,std::move(candidate));
    }
}
} // namespace group
