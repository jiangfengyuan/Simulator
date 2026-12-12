#pragma once
#include "group.hpp"
#include <map>
#include <memory>

// UI, CLI and headless automation use the same transaction boundary.
namespace play {
struct CashRisk {
    int company = 0;
    group::Money shortfall = 0;
};
struct Outlook {
    bool available = false;
    group::Report report;
    CashRisk risk; // first insolvent wallet, even if consolidated cash is positive
};
struct Desk {
    int week = 0, company = 0, ownership = 0;
    long long revision = 0;
    group::Money cash = 0, wallet = 0, spendable = 0, groupCash = 0, receivable = 0, dueThisWeek = 0;
    group::Money committed = 0, weeklyBudget = -1, spent = 0;
    group::Money receivingForDivisions = 0; // legal owner's total incoming from merged units only
    bool found = false;
    group::Quote standard, rush;
    Outlook thisWeek;
    group::ChallengeProgress challenge;
    std::vector<group::Proposal> proposals;
};
struct Change {
    int company = 0;
    std::string nameBefore, nameAfter;
    group::Money before = 0, after = 0, walletBefore = 0, walletAfter = 0;
    group::Money debtBefore = 0, debtAfter = 0;
    group::Money budgetBefore = -1, budgetAfter = -1, spentBefore = 0, spentAfter = 0;
    int reservedBefore = 0, reservedAfter = 0;
    int stakeBefore = 0, stakeAfter = 0, stockBefore = 0, stockAfter = 0, capacityBefore = 0, capacityAfter = 0;
    group::Org orgBefore = group::Org::Independent, orgAfter = group::Org::Independent;
    bool created = false;
};
struct Handover {
    int from = 0, to = 0, capacity = 0, stock = 0;
    group::Money cash = 0, debt = 0;
    std::vector<int> receivableContracts, resourceContracts, unpaidBills;
};
struct Effects {
    bool allowed = false;
    std::string reason;
    group::Money before = 0, after = 0; // consolidated cash, whole yuan
    std::vector<Change> companies;
    std::vector<group::Ledger> postings;
    std::vector<group::Contract> signedContracts;
    std::vector<group::Payable> newBills;
    group::Quote orderQuote; // includes proposed terms even for a declined order
    group::Money cashShortfall = 0; // immediate order cost after customer advance vs. its wallet
    Handover handover; // present on a successful merger (from != 0)
    Outlook endOfWeek;
};
class Preview {
public:
    const Effects& effects() const { return result_; }
    const group::Command& command() const { return action_; }
    long long baseRevision() const { return revision_; }
private:
    friend class Session;
    std::weak_ptr<int> identity_;
    long long revision_ = -1;
    Effects result_;
    group::Command action_;
};
struct Comparison {
    int week = 0;
    bool hasLeft = false, hasRight = false;
    group::Report left, right; // absent weeks are not zero-valued history
};
struct Origin {
    bool known = false;
    std::string sourceName;
    int week = 0;
    long long revision = 0;
};
std::vector<Comparison> compareWeeks(const group::State& left, const group::State& right);

class Session {
public:
    Session() = default;
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    bool create(const std::string& path, const std::string& sector, std::string& error,
                const std::string& name = {});
    bool open(const std::string& path, std::string& error);
    bool importLegacy(const std::string& source, const std::string& dest, std::string& error);
    bool forkTo(const std::string& newPath, std::string& error) const; // source remains active
    bool origin(Origin&,std::string&) const;
    bool loaded() const { return !!identity_; }
    const group::State& query() const { return state_; } // reference valid until next successful mutation
    Desk query(int company) const;
    Preview preview(const group::Command& command) const;
    bool commit(const Preview& preview, std::string& error);
    bool settleWeek(long long expectedRevision, std::string& error);
    bool reports(int firstWeek,std::size_t limit,std::vector<group::Report>&,std::string&) const;
    bool auditPage(long long offset,std::size_t limit,std::vector<group::Audit>&,std::string&) const;
    bool ledgerPage(long long offset,std::size_t limit,std::vector<group::Ledger>&,std::string&) const;
    bool contract(int id,group::Contract&,std::string&) const;
    bool payable(int id,group::Payable&,bool& outstanding,std::string&) const;
private:
    void attach(const std::string& path,group::State&& state);
    bool persist(group::State&& state,std::string& error);
    group::State state_;
    std::string path_;
    std::shared_ptr<int> identity_;
    // Derived solely from state_. Discard on attach even if the new slot
    // happens to have the same revision as the previous one.
    struct DeskCache {
        Outlook outlook;
        std::vector<group::Proposal> proposals;
        std::map<int, Desk> byCompany;
    };
    mutable std::unique_ptr<DeskCache> cache_;
};
}
