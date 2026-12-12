#include "group_session.hpp"
#include "group_store.hpp"
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <utility>

namespace play {
namespace {
bool fail(std::string& error,const char* why) { error=why; return false; }
group::State currentWeek(const group::State& source) {
    auto trial=source.operationsOnly();
    // Manager approval signatures live in this week's audit. Keep the entire
    // suffix so rolling the audit window during a preview works as in a commit.
    const auto first=std::find_if(source.audit.begin(),source.audit.end(),
        [&](const group::Audit& entry){ return entry.week==source.week; });
    trial.audit.assign(first,source.audit.end());
    return trial;
}
Outlook forecast(const group::State& from) {
    Outlook out;
    if (from.ended) return out;
    auto closing=currentWeek(from);
    std::string reason;
    if (group::settle(closing,reason) && closing.week==from.week+1 && !closing.reports.empty()) {
        out.available=true; out.report=closing.reports.back();
        out.risk.company=group::challengeProgress(closing).distressedUnit;
        if(out.risk.company) out.risk.shortfall=-group::usable(closing,out.risk.company);
    }
    return out;
}
}
void Session::attach(const std::string& path,group::State&& state) {
    path_=path; state_=std::move(state); identity_=std::make_shared<int>(0);
    cache_.reset();
}
bool Session::create(const std::string& path,const std::string& sector,std::string& error,
                     const std::string& name) {
    error.clear();
    if (!group::validCompanyName(name)) return fail(error,"请使用单行名称，最长 384 个 UTF-8 字节。");
    try {
        auto initial=group::start(sector);
        initial.companies.front().name=name;
        if (!groupstore::create(path,initial,error)) return false;
        attach(path,std::move(initial)); return true;
    } catch(const std::invalid_argument&) { return fail(error,"未知开局行业。"); }
}
bool Session::open(const std::string& path,std::string& error) {
    group::State fresh;
    if (!groupstore::load(path,fresh,error)) return false;
    attach(path,std::move(fresh)); return true;
}
bool Session::importLegacy(const std::string& source,const std::string& dest,std::string& error) {
    return groupstore::importLegacy(source,dest,error) && open(dest,error);
}
bool Session::forkTo(const std::string& dest,std::string& error) const {
    return loaded() ? groupstore::fork(path_,dest,error,state_.revision,&state_) : fail(error,"尚未打开存档。");
}
bool Session::origin(Origin& out,std::string& error) const {
    if(!loaded()) return fail(error,"尚未打开存档。");
    groupstore::BranchOrigin parent;
    if(!groupstore::branchOrigin(path_,parent,error)) return false;
    out={parent.known,parent.sourceName,parent.week,parent.revision};
    return true;
}
Desk Session::query(int company) const {
    Desk desk;
    const auto* c=group::find(state_,company);
    if (!loaded() || !c) return desk;
    if (!cache_) {
        auto fresh=std::make_unique<DeskCache>();
        fresh->outlook=forecast(state_);
        fresh->proposals=group::proposals(state_);
        cache_=std::move(fresh);
    }
    const auto prior=cache_->byCompany.find(company);
    if (prior!=cache_->byCompany.end()) return prior->second;
    desk.found=true; desk.company=company; desk.week=state_.week; desk.revision=state_.revision;
    desk.challenge=group::challengeProgress(state_);
    desk.ownership=group::stake(state_,company); desk.cash=c->cash;
    desk.wallet=group::usable(state_,company); desk.groupCash=desk.challenge.cash;
    desk.weeklyBudget=c->weeklyBudget; desk.spent=c->spent;
    desk.committed=group::committedCash(state_,company);
    desk.spendable=std::max<group::Money>(0,desk.wallet-desk.committed);
    if(c->weeklyBudget>=0)desk.spendable=std::min(desk.spendable,std::max<group::Money>(0,c->weeklyBudget-c->spent));
    if (company==1) for (const auto& r:state_.contracts) {
        const auto* owner=group::find(state_,r.unit);
        if(owner && owner->org==group::Org::Division) desk.receivingForDivisions+=r.total-r.advance;
    }
    for (const auto& r:state_.contracts) if (r.unit==company || (r.legacy && !r.unit && company==1)) {
        desk.receivable+=r.total-r.advance;
        if (r.due==state_.week) desk.dueThisWeek+=r.total-r.advance;
    }
    group::Command order; order.verb="order"; order.company=company; order.arg="standard";
    desk.standard=group::quote(state_,order); order.arg="rush"; desk.rush=group::quote(state_,order);
    desk.thisWeek=cache_->outlook;
    for (const auto& p:cache_->proposals) if (p.command.company==company) desk.proposals.push_back(p);
    cache_->byCompany.emplace(company,desk);
    return desk;
}
Preview Session::preview(const group::Command& action) const {
    Preview draft; draft.action_=action; draft.revision_=state_.revision; draft.identity_=identity_;
    Effects& out=draft.result_;
    if (!loaded()) { out.reason="尚未打开存档。"; return draft; }
    out.before=out.after=group::groupCash(state_);
    if (action.verb=="order" && group::find(state_,action.company)) {
        out.orderQuote=group::quote(state_,action);
        if(out.orderQuote.gross>0)
            out.cashShortfall=std::max<group::Money>(0,out.orderQuote.cost-out.orderQuote.advance-group::usable(state_,action.company));
    }
    auto candidate=currentWeek(state_);
    if (!group::apply(candidate,action,out.reason)) return draft;
    out.allowed=true; out.after=group::groupCash(candidate); out.endOfWeek=forecast(candidate);
    for (const auto& c:candidate.companies) {
        const auto* prior=group::find(state_,c.id);
        const auto wallet=group::usable(candidate,c.id);
        const int pct=group::stake(candidate,c.id);
        if (prior && prior->name==c.name && prior->cash==c.cash && prior->used==c.used && prior->org==c.org &&
            prior->debt==c.debt && group::usable(state_,c.id)==wallet && group::stake(state_,c.id)==pct &&
            prior->stock==c.stock && prior->capacity==c.capacity && prior->spent==c.spent &&
            prior->weeklyBudget==c.weeklyBudget) continue;
        Change d; d.company=c.id; d.created=!prior; d.after=c.cash; d.reservedAfter=c.used; d.orgAfter=c.org;
        d.nameAfter=c.name;
        if(prior) d.nameBefore=prior->name;
        d.walletAfter=wallet; d.debtAfter=c.debt;
        d.stakeAfter=pct; d.stockAfter=c.stock; d.capacityAfter=c.capacity;
        d.budgetAfter=c.weeklyBudget; d.spentAfter=c.spent;
        if (prior) { d.before=prior->cash; d.reservedBefore=prior->used; d.orgBefore=prior->org;
            d.walletBefore=group::usable(state_,c.id);d.debtBefore=prior->debt;
            d.stakeBefore=group::stake(state_,c.id);d.stockBefore=prior->stock;d.capacityBefore=prior->capacity;
            d.budgetBefore=prior->weeklyBudget;d.spentBefore=prior->spent; }
        out.companies.push_back(d);
    }
    out.postings=std::move(candidate.ledger);
    for (const auto& c:candidate.contracts) if (c.id>=state_.nextContract) out.signedContracts.push_back(c);
    for (const auto& p:candidate.payables) if (p.id>=state_.nextPayable) out.newBills.push_back(p);
    if(action.verb=="merge") {
        const auto* old=group::find(state_,action.company);
        auto& h=out.handover; h.from=old->id; h.to=1; h.cash=old->cash; h.debt=old->debt;
        h.capacity=old->capacity; h.stock=old->stock;
        for(const auto& r:state_.contracts) {
            if(r.unit==old->id)h.receivableContracts.push_back(r.id);
            if(r.resourceUnit==old->id && r.reserved && !r.delivered)h.resourceContracts.push_back(r.id);
        }
        for(const auto& b:state_.payables)if(b.unit==old->id)h.unpaidBills.push_back(b.id);
    }
    return draft;
}
bool Session::persist(group::State&& next,std::string& error) {
    if (state_.revision==std::numeric_limits<long long>::max()) return fail(error,"存档版本号超出范围。");
    next.revision=state_.revision+1;
    if (!groupstore::save(path_,next,state_.revision,error,&state_)) return false;
    state_=std::move(next); cache_.reset(); error.clear(); return true;
}
bool Session::commit(const Preview& draft,std::string& error) {
    if (!loaded() || draft.identity_.lock()!=identity_ || draft.revision_!=state_.revision)
        return fail(error,"预览已失效，请重新查看报价。");
    if (!draft.result_.allowed) { error=draft.result_.reason; return false; }
    group::State next;
    if (!group::prepareAction(state_,draft.action_,next,error)) return false;
    return persist(std::move(next),error);
}
bool Session::settleWeek(long long expectedRevision,std::string& error) {
    if (!loaded() || state_.revision!=expectedRevision) return fail(error,"周结算已失效，请刷新。");
    group::State next;
    if (!group::prepareSettlement(state_,next,error)) return false;
    return persist(std::move(next),error);
}
bool Session::reports(int week,std::size_t limit,std::vector<group::Report>& out,std::string& err) const {
    return loaded()?groupstore::reports(path_,week,limit,out,err):fail(err,"尚未打开存档。");
}
bool Session::auditPage(long long offset,std::size_t limit,std::vector<group::Audit>& out,std::string& err) const {
    return loaded()?groupstore::auditPage(path_,offset,limit,out,err):fail(err,"尚未打开存档。");
}
bool Session::ledgerPage(long long offset,std::size_t limit,std::vector<group::Ledger>& out,std::string& err) const {
    return loaded()?groupstore::ledgerPage(path_,offset,limit,out,err):fail(err,"尚未打开存档。");
}
bool Session::contract(int id,group::Contract& out,std::string& err) const {
    return loaded()?groupstore::contract(path_,id,out,err):fail(err,"尚未打开存档。");
}
bool Session::payable(int id,group::Payable& out,bool& unpaid,std::string& err) const {
    return loaded()?groupstore::payable(path_,id,out,unpaid,err):fail(err,"尚未打开存档。");
}
std::vector<Comparison> compareWeeks(const group::State& a,const group::State& b) {
    std::vector<Comparison> out;
    size_t i=0,j=0;
    while (i<a.reports.size() || j<b.reports.size()) {
        const int wa=i<a.reports.size()?a.reports[i].week:std::numeric_limits<int>::max();
        const int wb=j<b.reports.size()?b.reports[j].week:std::numeric_limits<int>::max();
        Comparison row; row.week=std::min(wa,wb);
        if (wa==row.week) { row.hasLeft=true; row.left=a.reports[i++]; }
        if (wb==row.week) { row.hasRight=true; row.right=b.reports[j++]; }
        out.push_back(row);
    }
    return out;
}
}
