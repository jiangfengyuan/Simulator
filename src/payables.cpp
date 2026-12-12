#include "group.hpp"
#include <algorithm>
#include <set>

namespace group {
namespace {
constexpr int billLimit = 1024, idLimit = 1000000000, supplierTerm = 2;
constexpr Money maxInvoice = 1000000000LL;
constexpr Money maxCommitment = 1000000000000000LL;

// 0 denotes the shared pool. A division's wallet follows the parent on every
// lookup, so unpaid invoices move with the business without changing identity.
int wallet(const State& s, int unit) {
    const Company* c = find(s,unit);
    if (!c) return -1;
    if (c->org == Org::Division) c = find(s,1);
    return !c ? -1 : c->org == Org::Pool ? 0 : c->id;
}
bool reject(std::string& reason, const char* text) { reason = text; return false; }
} // namespace

Money committedCash(const State& s, int unit) {
    const int key = wallet(s,unit);
    if (key < 0) return 0;
    Money sum = 0;
    for (const auto& p : s.payables) if (wallet(s,p.unit) == key) sum += p.amount;
    return sum;
}

bool validRecord(const Payable& p) {
    return p.id>=1 && p.id<idLimit && p.unit>0 && p.issuedWeek>=1 && p.issuedWeek<=sim::maxWeek &&
           p.due==p.issuedWeek+supplierTerm && p.units>=1 && p.units<=10000 &&
           p.amount>0 && p.amount<=maxInvoice;
}

bool validPayables(const State& s) {
    if (s.nextPayable < 1 || s.nextPayable > idLimit || s.payables.size() > billLimit) return false;
    std::set<int> seen;
    for (const auto& p : s.payables) {
        if (!validRecord(p) || p.id >= s.nextPayable || !seen.insert(p.id).second ||
            !find(s,p.unit) || stake(s,p.unit) <= 50 || p.issuedWeek < s.historyStart ||
            p.issuedWeek > s.week || p.due < s.week)
            return false;
    }
    return true;
}

bool buyResourcesOnCredit(State& s,const Command& cmd,std::string& reason) {
    if (s.ended || cmd.verb != "credit-resource" || cmd.amount < 1 || cmd.amount > 10000)
        return reject(reason,"赊购数量须为 1–10000 单位，且公司仍在经营。");
    auto it=std::find_if(s.companies.begin(),s.companies.end(),[&](const Company& c){return c.id==cmd.company;});
    if (it==s.companies.end() || stake(s,it->id)<=50) return reject(reason,"缺少该业务的经营权。");
    if (s.payables.size()>=billLimit || s.nextPayable>=idLimit) return reject(reason,"未付票据或编号已达上限。");
    if (s.week >= sim::maxWeek - supplierTerm) return reject(reason,"到期周超出可结算范围。");

    const auto data=sim::industryProfile(it->sector);
    const bool isStock=resourceType(it->sector)==Resource::Stock;
    const Money charge=cmd.amount*(isStock ? data.outlay/4 : data.overhead);
    int& quantity=isStock ? it->stock : it->capacity;
    if (quantity+cmd.amount>1000000) return reject(reason,"资源容量已达上限。");
    if (charge<=0 || charge>maxInvoice || it->spent>maxCommitment-charge ||
        (it->weeklyBudget>=0 && charge>it->weeklyBudget-it->spent))
        return reject(reason,"本周预算不足，无法承诺这笔供应商账款。");

    Payable bill{s.nextPayable++,it->id,s.week,s.week+supplierTerm,static_cast<int>(cmd.amount),charge};
    s.payables.push_back(bill);
    quantity+=bill.units; it->spent+=charge;
    s.ledger.push_back({s.week,it->id,0,0,"supplier_credit",0,bill.id});
    reason="收到资源 "+std::to_string(bill.units)+" 单位，本周已承诺 "+std::to_string(charge)+
        " 元。供应商账单 #"+std::to_string(bill.id)+" 将在第 "+std::to_string(bill.due)+" 周结算时支付。";
    return true;
}

void settlePayables(State& s,Report& r,void (*postPayment)(State&,const Payable&)) {
    // All due bills settle once in the candidate for this week. A failed outer
    // transaction discards both the cash movements and removal of these bills.
    for (const auto& p:s.payables) if (p.due==s.week) {
        postPayment(s,p);
        r.payablesPaid+=p.amount;
    }
    s.payables.erase(std::remove_if(s.payables.begin(),s.payables.end(),
        [&](const Payable& p){return p.due==s.week;}),s.payables.end());
}
} // namespace group
