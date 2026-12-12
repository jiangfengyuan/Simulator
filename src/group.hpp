#ifndef SIMULATOR_GROUP_HPP
#define SIMULATOR_GROUP_HPP
#include "sim.hpp"
#include <string>
#include <vector>

namespace group {
using Money = long long;
enum class Org { Independent, Pool, Division };
enum class Resource { Stock, Equipment, Hours };
struct Terms {
    int units = 1, price = 100, advance = 0, delivery = 0;
}; // price and advance in percent; delivery is weeks after signing
struct Policy {
    bool orders = false, resources = false, finance = false, approval = true;
    int priority = 5, capacity = 100;
    Money limit = 50000, reserve = 0;
}; // scoped to a business unit (one sector); capacity is a percent of available resources
struct Company {
    int id = 0;
    std::string sector;
    Org org = Org::Independent;
    Money cash = 0, debt = 0; // for pool members, cash is their signed claim on the common wallet
    int stock = 0, capacity = 2, used = 0;
    bool ordered = false, approved = false, dismissed = false;
    Policy policy;
    Money weeklyBudget=-1, spent=0; // gross new operating commitments, excluding financing and transfers
    std::string name; // UTF-8 display name for this save; empty uses the industry and stable id
};
struct Holding { int unit = 0, percent = 0; }; // group owns this percentage; root is implicitly 100%
struct Payable {
    int id = 0, unit = 0, issuedWeek = 0, due = 0, units = 0;
    Money amount = 0; // contracted supplier invoice; unit remains the original business after a merger
};
struct Contract {
    int id = 0, unit = 0, signedWeek = 0, deliverWeek = 0, due = 0;
    Terms terms;
    Money total = 0, advance = 0, cost = 0;
    bool delivered = false, legacy = false;
    int resourceUnit = 0, reserved = 0; // source retained across a merger; stock is consumed on signing
    bool rush = false;
    bool managerSigned = false;
    int signer = 0; // legal company at signing, immutable; imported unknown origin = 0
}; // unit is original operating unit, including a retained division; only outstanding contracts persist
struct Ledger {
    int week = 0, unit = 0, other = 0, contract = 0;
    std::string kind;
    Money amount = 0; // signed, positive into unit; internal movements have two opposite entries
    int payable = 0; // supplier invoice reference, separate from customer contract id
};
struct Audit {
    int week = 0, unit = 0;
    std::string actor, action, status, reason, alternative;
    Money expected = 0, actual = 0;
    int contract = 0;
};
struct Report {
    int week = 0, collected = 0;
    Money open = 0, close = 0, receipts = 0, expenses = 0, interest = 0;
    Money payablesPaid = 0; // cash paid to suppliers, excludes operating overhead in expenses
};
// Trial calculations only need the active business data and applicable approvals.
struct Operations {
    long long revision = 0; // session increments once at successful persistent commit
    int week = 1, nextCompany = 2, nextContract = 1, completed = 0, market = 0;
    int nextPayable = 1;
    sim::Mode mode = sim::Mode::Challenge;
    bool ended = false, won = false;
    int historyStart = 1; // earliest week with native detailed business records
    long long ledgerBase=0, auditBase=0, reportBase=0;
    Money weekOpening=120000; // on migration this is the cash at import, the first observable opening
    std::vector<Company> companies;
    std::vector<Holding> holdings;
    std::vector<Payable> payables; // outstanding only, archived cash movements remain in ledger
    std::vector<Contract> contracts;
};
struct State : Operations {
    std::vector<Contract> lastClosed; // most recently settled contracts, including same-week manager orders
    std::vector<Ledger> ledger;
    std::vector<Audit> audit;
    std::vector<Report> reports;

    State operationsOnly() const {
        State trial;
        static_cast<Operations&>(trial) = *this;
        return trial;
    }
};
struct Command {
    std::string verb, arg; // examples: order / rush, expand / retail, market / low
    int company = 1;
    Money amount = 0;
    Terms terms;
    Policy policy;
    int resourceUnit = 0; // optional explicit resource supplier for an order, 0 selects this business
};
struct Quote {
    bool accepted = false;
    std::string reason;
    Resource resource = Resource::Hours;
    int needed = 0, available = 0, deliverWeek = 0, due = 0;
    Money cost = 0, gross = 0, advance = 0;
    int resourceUnit = 0;
    int maximumPrice = 0; // percent, derived by the quote engine for the current terms
};
struct Proposal {
    Command command;
    std::string reason, alternative;
    Money expected = 0;
    bool needsApproval = false; // manual mandate or a one-off limit exception
};
struct ChallengeProgress {
    int deadline = 26, requiredOrders = 10, completed = 0;
    Money requiredCash = 180000, cash = 0, debt = 0, unpaidSuppliers = 0;
    int distressedUnit = 0; // first insolvent independent wallet or member of an insolvent pool
    bool targetsMet() const { return cash>=requiredCash && debt==0 && completed>=requiredOrders && !distressedUnit; }
};
ChallengeProgress challengeProgress(const State&);

State start(const std::string& sector);
bool validCompanyName(const std::string& name);
bool valid(const State&);
// Per-record bounds also apply to archived records read outside the state window.
bool validRecord(const Contract&);
bool validRecord(const Payable&);
bool validRecord(const Ledger&);
bool validRecord(const Audit&);
bool validRecord(const Report&);
const Company* find(const State&,int unit);
int stake(const State&,int unit);
Resource resourceType(const std::string& sector);
Money usable(const State&,int unit);
Money committedCash(const State&,int unit); // unpaid supplier invoices charged to the same wallet
bool validPayables(const State&);
bool buyResourcesOnCredit(State&,const Command&,std::string& reason);
// Post each due payment using the standard operating-unit cash/ledger function.
void settlePayables(State&,Report&,void (*postPayment)(State&,const Payable&));
Money groupCash(const State&);
Quote quote(const State&,const Command&);
// Verbs: order (arg standard/rush), resource, borrow, repay, expand/acquire/invest
// (arg sector), fund, dividend, pool, leave, merge, policy, takeover, approve,
// dismiss, market (arg low/normal/high), grant, sandbox, developer, rename (arg name).
// For finance/resource actions amount is yuan/resource units. fund moves root cash
// to company. dividend distributes the indicated total from the specified company.
bool apply(State&,const Command&,std::string& reason);
bool settle(State&,std::string& reason);
// Build a single candidate for clients that must persist it before replacing
// their live state. On failure both the input and output remain unchanged.
bool prepareAction(const State& current,const Command&,State& next,std::string& reason);
bool prepareSettlement(const State& current,State& next,std::string& reason);
// Manager planner implemented separately; operating actions share the player rules.
std::vector<Proposal> proposals(const State&);
std::string planSignature(const State&,int unit);
void runManagers(State&);
bool managerApply(State&,const Command&,std::string& reason); // internal; rule-checked, no extra player audit
} // namespace group
#endif
