#pragma once

#include "catalog.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace world {
constexpr std::size_t MaxOpenJobs=16384;
constexpr std::size_t MaxBills=32768; // separate vintages during the liquidation grace period
enum Account {
    Cash, Inventory, Work, Receivables, Equipment, LoanBook, Investments, Allowance,
    Payables, Borrowings, Deposits, Advances, Capital,
    Sales, InterestIncome, Fees, OtherIncome, Materials, Payroll, Rent, Advertising,
    Operations, Funding, CreditLoss, Tax, Depreciation, FxDifference, AccountCount
};
const char* accountName(int account);
struct Book {
    std::array<Amount,AccountCount> balance{};
    void post(int debit,int credit,Amount amount);
    Amount get(int account) const {return balance.at(account);}
    Amount cash() const {return balance[Cash];}
    Amount income() const;
    Amount profit() const;
    Amount assets() const;
    Amount liabilities() const;
    Amount equity() const;
    bool valid() const;
};
struct Entry {
    Tick time=0;
    int site=0, job=0, debit=0, credit=0;
    Amount value=0;
    std::string memo;
};
struct Summary {
    Tick time=0;
    Amount sales=0, profit=0, cash=0, change=0, operating=0, investing=0, financing=0;
    int completed=0;
};
enum class Stage {
    Accepted, Working, Ready, Review, Transit, Invoiced, Overdue, Active, Inbound, Completed
};
enum class Op {
    Buy, CreditBuy, Accept, Start, Deliver, Fix, Collect, Extend, WriteOff, Cancel,
    Price, Promote, Quality, Segment, Hire, Release, Train, Equipment, Delegate, Budget, Reserve,
    Licence, Mandate, Terms, Risk, Deposit, ReturnDeposit, Loan, Repay, Investor, Rescue, Restructure, Liquidate,
    Restart, Partner, Branch, Invest, Acquire, Sell, Transfer, Channel, Shift, Rename, Acknowledge,
    Withdraw, Arrange, Relocate, Joint, Divest, Remit, Reinvest, MinimumMargin, RiskLimit, Pass, Position,
    MineLine, PositionWithReserve
};
struct Command {
    Op op=Op::Accept;
    int site=1;          // stable branch id
    Amount value=0;      // count, basis points or functional minor units, depending on action
    int target=0;        // job, market or firm id
    int option=0;        // route / days / alternate supplier / policy flag
    std::string text;
};
enum Responsibility { Purchasing=1, SalesDesk=2, Fulfilment=4, Collections=8, ManageAll=15 };
enum class Standing { Operating, Review, WindDown, Arrangement };
enum class Establishment { Local, Branch, Acquired };
struct StockLot {
    Tick received=0;
    int grade=1, units=0;
    Amount cost=0;
};
struct Campaign {
    Tick end=0;
    int segment=0;
    Amount cost=0;
};
struct Customers {
    int served=0, regulars=0, sold=0, returning=0;
    Amount acquiredSales=0;
};
struct OutletTotals {
    Amount sales=0, costs=0, receipts=0, marketing=0, attributed=0;
    Amount shipped=0, returning=0, completed=0;
};
struct OutletReview {
    int days=0;
    OutletTotals totals;
};
struct Unit {
    int id=1, city=3, kind=Retail, partner=0;
    bool licensed=false, mandated=false, specialistDone=false;
    Book institution; // third-party licensed principal, never consolidated into player cash
    int staff=1, skill=0, equipment=1, quality=1, segment=0, channel=0, shift=0;
    int price=100, loyalty=50, risk=1, rate=730, term=30;
    int stock=0, demandUsed=0, delivered=0, repeated=0, returned=0;
    int authorized=0, resource=120, failures=0;
    Amount stockCost=0, budget=0, reserve=0, spent=0, ads=0, sales=0, outlay=0;
    Amount assetValue=0, allocatedCapital=0;
    Tick marketingEnd=0, lastManaged=0, stopUntil=0;
    Standing standing=Standing::Operating;
    Establishment entry=Establishment::Local;
    Tick entered=0, changed=0;
    bool tradeReview=false;
    Amount threshold=0; // cumulative margin already allocated to foreign earnings
    std::string ruling;
    std::vector<StockLot> lots;
    std::vector<Campaign> campaigns;
    std::array<Customers,3> customers{};
    int payrollStaff=0, overtime=0, creditUnits=0, paidBatches=0;
    int minMargin=0, riskLimit=250, late=0, tradingDays=0;
    Amount marketingSpend=0, receipts=0, collectedToday=0;
    Tick notified=0;
    std::vector<OutletTotals> closes; // cumulative balances at the last 31 closes
};
struct Job {
    int id=0, site=0, kind=0, client=0, units=0, output=0, staff=1, partner=0;
    int term=0, risk=0, rate=0, quality=0, renewals=0, extensions=0;
    bool starter=false, delegated=false, mandated=false;
    Stage stage=Stage::Accepted;
    Tick signedAt=0, started=0, due=0, duration=0;
    Amount price=0, cost=0, gross=0, fee=0, foreign=0, reserve=0, principal=0;
    Amount advance=0, exposure=0, received=0, loss=0, funding=0, service=0;
    int chance=0;
    Tick deadline=0;
    int segment=0, skill=0, shift=0, lgd=3000, returning=0, promoted=0;
    Amount hold=0;
    bool rated=false, legacy=false;
};
struct Bill {
    int site=0, supplier=0;
    Tick due=0;
    Amount amount=0;
    Tick arrears=0;
};
struct Firm {
    int id=0, city=0, kind=0, role=0;
    int employees=0, lots=0, quality=1, price=100, equityShare=0;
    int supplier=0, customer=0, defaults=0, generation=0, contracts=0;
    Tick insolvent=0;
    Amount stakeCost=0, lastSales=0, lastResult=0, contracted=0;
    Book book;
};
struct Event {
    Tick time=0;
    std::string note;
};
struct LocalPath {int city=0; Path path;};
struct Venture {
    int city=0, kind=0;
    Tick entered=0, ready=0, ended=0;
    Amount cost=0, paid=0;
    Book book; // local operating company, 40% group interest, never consolidated
};
struct Earnings {
    int city=0, kind=0;
    Amount due=0, local=0, scale=1000000;
};
struct World {
    ScenarioSpec spec;
    Tick now=0, foundedAt=0, restrictedUntil=0, rescueDue=0;
    std::int64_t revision=0;
    int nextJob=1, failures=0, ownerShare=100, completed=0, dailyJobs=0, credit=60;
    bool bankrupt=false, challengeDone=false, won=false, rescued=false;
    int lender=0;
    Amount opening=0, openingIncome=0, openingProfit=0, monthProfit=0, initial=0;
    Amount rescue=0, interestRest=0, capex=0, financeFlow=0;
    Amount bookScale=1000000;
    int attentionJob=0;
    std::string attention;
    Path path;
    Book book;
    std::vector<Unit> sites;
    std::vector<Job> jobs;
    std::vector<Bill> bills;
    std::vector<Firm> firms;
    std::vector<Entry> ledger;
    std::vector<Summary> days;
    std::vector<Event> events;
    std::vector<Event> branches;
    // The initial capital origin and functional currency remain spec.city.
    // Moving operations changes only this stable site reference.
    int primary=1;
    bool migrated=false;
    std::vector<LocalPath> otherPaths;
    std::vector<Venture> ventures;
    std::vector<Earnings> earnings;
    bool legacyChallenge=false;
    Tick rescueLate=0;
    int receiptMonth=0, priorReceiptMonth=0;
    Amount customerCash=0, lastMonthCash=0, priorMonthCash=0;
};
struct Quote {
    int available=0, capacity=0, used=0, rivals=0, units=0;
    int clients=0, clientLimit=0;
    int conversion=0, audience=0, repeat=0, defaultBps=0;
    Tick duration=0;
    Amount cost=0, price=0, total=0, contribution=0, principal=0, riskLoss=0, fee=0;
    bool starter=false, mandated=false;
    Amount funding=0, service=0, upfront=0, bridge=0;
    Tick receipt=0;
    int client=0, term=0;
    std::string buyer, product, unit, work, handover, reason;
    int stockNeeded=0, returning=0, promoted=0, lgd=0, prospects=0, shared=0, lapseBps=0;
    Tick ready=0, deadline=0;
    Amount commitment=0;
    std::string feedback;
};
struct OperatingLimits {
    int maxStaff=40;
    bool shares=true;
    bool ownerOnly() const {return maxStaff==1;}
};
struct Permit {
    Amount capital=0, cost=0;
    int staff=0, skill=0, credit=0, completed=0;
    bool historical=false;
    std::string gap, mandateGap;
};
struct Offer {
    std::string customer, terms;
    Quote quote;
};
struct Review {
    int days=0, completed=0;
    Amount sales=0, profit=0, operating=0, financing=0, investing=0;
};
struct CashDay {
    Tick until=0;
    Amount receipts=0,operations=0,obligations=0,balance=0,lowest=0;
};
struct CashForecast {
    Amount reserved=0,opening=0,gap=0;
    std::array<CashDay,7> days{};
};
struct Priority {
    int site=0, job=0;
    std::string title, detail;
    enum Destination { Work, Cashflow, Team, Pricing, Policy } destination=Work;
};
struct Adjustment {
    Command proposal;
    std::string title, reason;
};
struct Preview {
    Command command;
    bool allowed=false;
    Amount before=0, after=0, profit=0;
    std::int64_t revision=0;
    std::string reason, effect;
private:
    friend class Session;
    std::uint64_t session=0;
    Command validated;
};
int attentionSite(const World&);
const Unit* site(const World& w,int id);
const Unit& mainSite(const World& w);
const Path& pathAt(const World& w,int city);
const char* standingName(Standing status);
bool trading(const Unit& u);
bool pendingDecision(const World& w);
bool closingOnly(const World& w);
bool canArrange(const World& w,const Unit& u);
std::vector<std::string> arrangementStatement(const World& w,const Unit& u);
std::string decisionMessage(const World& w);
OperatingLimits operatingLimits(const World& w,const Unit& u);
bool canIssueShares(const World& w,const Unit& u);
std::string operationBlock(const World& w,const Unit& u);
// Evaluate the original counterparty, not the unit's next trading partner.
std::string contractBlock(const World& w,const Job& j);
std::string billBlock(const World& w,const Bill& b);
std::string expansionBlock(const World& w,int city,int kind,Op action);
std::vector<std::string> businessHistory(const World& w,int city,int kind);
const Job* job(const World& w,int id);
const Firm* firm(const World& w,int id);
int firmId(int id,int role);
std::string firmName(const Firm& firm);
std::string stageName(Stage stage);
std::string productName(const Unit& u);
std::string actionName(const World& w,const Job& j);
std::string status(const World& w,const Job& j);
std::vector<const Job*> workQueue(const World& w,int id,int pinned=0,std::size_t limit=0);
std::string nextStep(const World& w,int siteId);
std::string describe(const World& w,const Job& j);
std::string milestone(const World& w);
std::string message(const World& w);
std::string cash(const World& w,Amount value);
Amount currentUnits(const World& w,Amount value);
Amount bookUnits(const World& w,Amount value);
Amount interest(Amount principal,int rate,int days);
Amount availableCapital(const World& w);
Amount freeForGrowth(const World& w);
Amount fundingGap(const World& w,const Quote& q);
Amount authorizedCommitments(const World& w,int siteId);
Amount operatingProfit(const World& w);
Amount overdueBalance(const World& w);
Tick liquidationDate(const World& w);
int usableStock(const Unit& u,int grade);
const char* gradeName(int grade);
Amount payroll(const World& w,const Unit& u);
Amount siteOverhead(const World& w,const Unit& u);
Amount siteCost(const World& w,const Unit& u);
CashForecast forecast(const World&);
Amount sevenDayGap(const World& w);
Review reviewPeriod(const World& w,int days);
OutletReview reviewOutlet(const Unit& u,int days);
std::string reviewAdvice(const World& w,int days);
std::vector<Priority> priorities(const World& w,int selected);
Adjustment adjustment(const World& w,int id);
Offer compareOffer(const World& w,int id,int segment);
const char* audienceName(int kind,int segment);
std::string operatingTip(const Unit& u);
std::string customerReport(const World& w,int id);
std::string challengeStatus(const World& w);
std::string tradingAdvice(const World& w,int siteId,const Quote& q);
std::string breakEven(const World& w,int siteId,const Quote& q);
Amount dailyCost(const World& w);
Amount stockPrice(const World& w,int siteId,bool alternative=false);
Market localMarket(const World& w,const Unit& u);
Quote quote(const World& w,int siteId,int count=0);
Quote feasibleOffer(const World& w,int siteId,bool manager);
Amount openingCapital(const World& w,const Unit& u);
Amount openingCapital(const ScenarioSpec& spec);
Permit permit(const World& w,int siteId);
Amount investmentQuote(const World& w,int siteId,int share);
Amount entryQuote(const World& w,int cityId,int kind);
Command recommended(const World& w,int siteId);
Tick nextEvent(const World& w);
Tick nextDecision(const World& w,int siteId);
Summary today(const World& w);
bool check(const World& w,std::string& error);
World create(const ScenarioSpec& spec);
std::string execute(World& w,const Command& c);
bool advance(World& w,Tick target);
std::string dump(const World& w);
std::uint64_t digest(const World& w);
std::uint64_t outcomeDigest(const World& w);

class Session {
public:
    Session();
    ~Session();
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    bool create(const ScenarioSpec& spec,const std::string& path,std::string& error);
    bool open(const std::string& path,std::string& error);
    bool forkTo(const std::string& path,std::string& error) const;
    const std::string& activePath() const {return path_;}
    bool loaded() const {return bool(store_);}
    bool needsReload() const;
    const World& query() const {return state_;}
    Preview preview(const Command& command) const;
    bool commit(const Preview& p,std::string& error);
    bool advanceTo(Tick t,std::int64_t expectedRevision,std::string& error);
private:
    struct Store;
    std::unique_ptr<Store> store_;
    World state_;
    std::string path_;
    std::uint64_t session_=0;
    bool save(World& updated,std::string& error);
};
} // namespace world
