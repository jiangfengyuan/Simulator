#include "sim.hpp"
#include <climits>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

#define CHECK(expr) do { if (!(expr)) { std::cerr << "FAIL line " << __LINE__ << ": " #expr << "\n"; return 1; } } while (0)
using namespace sim;

static bool run(State& s, const std::string& verb, const std::string& arg = "") {
    std::string feedback;
    return tryAct(s,verb,arg,feedback);
}

int main() {
    State won;
    // Captured from the original campaign. Match by stable id, not menu index.
    struct Original { const char* id; int phase, cost, margin, lag, overhead; };
    static const Original original[] = {
        {"agriculture",0,9000,7900,2,2800}, {"mining",1,18500,11700,3,5100},
        {"manufacturing",2,15000,10200,2,4300}, {"energy",3,17000,11100,2,4700},
        {"environment",4,11500,8900,2,3600}, {"construction",5,21000,13200,3,5700},
        {"wholesale",0,15400,9000,1,3500}, {"retail",1,7600,6800,0,2400},
        {"logistics",2,12500,9400,1,3900}, {"food",3,6700,6900,0,2900},
        {"hospitality",4,7100,7800,1,3200}, {"software",5,8500,9300,2,3500},
        {"telecom",0,10500,9000,2,3400}, {"finance",1,8200,9200,2,3700},
        {"property",2,12600,9700,2,4100}, {"rental",3,10300,8500,1,3300},
        {"research",4,8900,10800,3,4200}, {"personal",5,5800,6600,0,2050},
        {"education",0,6300,7700,1,2700}, {"health",1,9400,9000,2,3400},
        {"media",2,7300,8600,2,3200}, {"sport",3,6400,7500,1,2850}
    };
    CHECK(sectors().size() == sizeof(original)/sizeof(original[0]));
    for (const Original& baseline : original) {
        const auto p = industryProfile(baseline.id);
        CHECK(p.id == baseline.id && !p.name.empty() && !p.contract.empty());
        CHECK(p.phase == baseline.phase && p.outlay == baseline.cost &&
              p.margin == baseline.margin && p.lag == baseline.lag && p.overhead == baseline.overhead);
        for (bool rush : {false, true}) {
            const auto q = firstWeekQuote(p.id, rush);
            auto s = start(p.id);
            CHECK(q.openingCash == s.cash && q.overhead == baseline.overhead);
            CHECK(run(s,"order", rush ? "rush" : "standard") && s.receipts.size() == 1);
            CHECK(q.cashAfterSigning == s.cash && q.outlay == q.openingCash - s.cash &&
                  q.receivable == s.receipts[0].amount && q.dueWeek == s.receipts[0].due);
            settle(s);
            CHECK(q.cashAfterSettlement == s.cash);
        }
        // Six successive quotes exercise every point of each original cycle.
        static const int pct[6] = {100,110,104,94,90,98};
        const auto first = firstWeekQuote(baseline.id);
        const auto contract = baseline.cost + baseline.margin * pct[baseline.phase] / 100;
        CHECK(first.openingCash == 120000 && first.outlay == baseline.cost &&
              first.cashAfterSigning == 120000 - baseline.cost && first.receivable == contract &&
              first.dueWeek == 1 + baseline.lag && first.overhead == baseline.overhead &&
              first.cashAfterSettlement == 120000 - baseline.cost - baseline.overhead +
                  (baseline.lag == 0 ? contract : 0));
        auto s = start(p.id);
        for (int w = 1; w <= 6; ++w) {
            CHECK(run(s,"order","standard"));
            CHECK(s.receipts.back().amount == baseline.cost +
                  baseline.margin * pct[(baseline.phase+w-1)%6] / 100);
            CHECK(s.receipts.back().due == w + baseline.lag);
            settle(s);
        }
    }
    const auto retail = firstWeekQuote("retail"), mfg = firstWeekQuote("manufacturing");
    CHECK(retail.outlay == 7600 && retail.receivable == 15080 && retail.dueWeek == 1 &&
          retail.cashAfterSigning == 112400 && retail.cashAfterSettlement == 125080);
    CHECK(mfg.outlay == 15000 && mfg.receivable == 25608 && mfg.dueWeek == 3 &&
          mfg.cashAfterSigning == 105000 && mfg.cashAfterSettlement == 100700);
    for (const auto& i : sectors()) {
        auto s = start(i.id);
        CHECK(valid(s) && s.cash == 120000 && !s.ordered && s.week == 1);
        CHECK(!desk(s).empty());
        CHECK(!run(s,"developer") && !run(s,"grant","1") && !run(s,"market","high"));
        for (int w = 1; w <= 26; ++w) {
            CHECK(valid(s) && s.week == w);
            // Leave the final weeks free to collect cash before the challenge deadline.
            if (w <= 23) {
                CHECK(run(s,"order","standard"));
                const auto balance = s.cash;
                CHECK(!run(s,"order","rush") && s.cash == balance);
                CHECK(valid(s));
            }
            settle(s);
            CHECK(valid(s));
        }
        if (!challengeWon(s)) std::cerr << "sector=" << i.id << " cash=" << s.cash << "\n";
        CHECK(challengeEnded(s) && challengeWon(s));
        CHECK(s.completed == 23 && s.receipts.empty());
        won = s;
    }
    bool threw = false;
    try { start("unknown"); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { industryProfile("unknown"); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { firstWeekQuote("unknown"); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    auto a = start("software"), b = a;
    CHECK(run(a,"order","standard") && run(b,"order","rush"));
    CHECK(a.cash > b.cash && a.receipts[0].due < b.receipts[0].due &&
          a.receipts[0].amount < b.receipts[0].amount);
    auto due = a.receipts[0].due;
    while (a.week <= due) {
        const bool collecting = (a.week == due);
        settle(a);
        CHECK(valid(a) && (a.completed == (collecting ? 1 : 0)));
    }
    auto loan = start("retail"), noLoan = loan;
    CHECK(run(loan,"borrow","101") && loan.debt == 101);
    settle(loan); settle(noLoan);
    CHECK(loan.cash == noLoan.cash + 99);
    CHECK(run(loan,"repay","101") && loan.debt == 0 && loan.cash == noLoan.cash - 2);
    CHECK(!run(loan,"borrow","60001") && !run(loan,"borrow","9223372036854775808"));
    CHECK(!run(loan,"repay","-1"));
    auto failing = start("construction");
    CHECK(run(failing,"expand","construction")); // high investment increases fixed costs
    while (!challengeEnded(failing)) settle(failing);
    CHECK(!challengeWon(failing) && valid(failing) && failing.cash < 0 && failing.week < 27);
    CHECK(!run(failing,"developer"));
    const auto last = failing.week; settle(failing); CHECK(last == failing.week);
    auto timeout = start("personal");
    while (!challengeEnded(timeout)) settle(timeout);
    CHECK(valid(timeout) && !challengeWon(timeout) && timeout.week == 27 && timeout.cash > 0);

    State ordinary = won, dev = won;
    CHECK(run(ordinary,"sandbox") && run(dev,"developer") && valid(ordinary) && valid(dev));
    CHECK(!run(ordinary,"developer") && !run(dev,"sandbox"));
    CHECK(!run(ordinary,"grant","1") && !run(ordinary,"market","low"));
    CHECK(run(dev,"grant","500000"));
    auto money = dev.cash;
    CHECK(run(dev,"grant","-500") && dev.cash == money-500);
    CHECK(!run(dev,"grant","-1000000000000000") && dev.cash == money-500);
    CHECK(!run(dev,"grant","-0") && !run(dev,"market","other"));
    CHECK(run(dev,"quote","agriculture") && run(dev,"invest","agriculture"));
    CHECK(dev.businesses.back().stake == 20 && !run(dev,"expand","agriculture"));
    CHECK(run(dev,"acquire","agriculture") && dev.businesses.back().stake == 100 &&
          dev.businesses.back().level == 2 && !run(dev,"invest","agriculture"));
    CHECK(run(dev,"expand","agriculture") && dev.businesses.back().level == 3);
    CHECK(run(dev,"expand","retail") && dev.businesses.back().stake == 100 &&
          dev.businesses.back().level == 1 && valid(dev));
    State pivot = dev;
    CHECK(!run(pivot,"focus","rental"));
    CHECK(run(pivot,"order","rush") && !run(pivot,"focus","retail"));
    settle(pivot);
    const auto oldInvoice = pivot.receipts[0];
    CHECK(run(pivot,"focus","retail") && pivot.home == "retail");
    CHECK(run(pivot,"order","standard") && pivot.receipts.back().due == pivot.week &&
          pivot.receipts[0].amount == oldInvoice.amount && pivot.receipts[0].due == oldInvoice.due);
    CHECK(valid(pivot));
    auto low = dev, high = dev;
    CHECK(run(low,"market","low") && run(high,"market","high"));
    CHECK(run(low,"order","standard") && run(high,"order","standard"));
    CHECK(low.receipts.back().amount < high.receipts.back().amount);
    const auto locked = low.receipts.back().amount;
    CHECK(run(low,"market","high") && low.receipts.back().amount == locked);
    CHECK(run(low,"market","low"));
    for (int n = 0; n < 5; ++n) {settle(low); settle(high);}
    CHECK(valid(low) && valid(high) && high.cash > low.cash);

    auto finalWeek = start("retail");
    finalWeek.week = maxWeek - 1; finalWeek.won = true; finalWeek.mode = Mode::Sandbox;
    CHECK(!run(finalWeek,"order","rush") && finalWeek.cash == 120000 && finalWeek.receipts.empty());
    CHECK(run(finalWeek,"order","standard"));
    settle(finalWeek);
    CHECK(finalWeek.week == maxWeek && finalWeek.completed == 1 && !run(finalWeek,"order","standard"));
    State broken = won; broken.cash = LLONG_MAX; CHECK(!valid(broken));
    broken = dev; broken.week = INT_MAX; CHECK(!valid(broken));
    broken = dev; broken.market = 2; CHECK(!valid(broken));
    broken = ordinary; broken.market = -1; CHECK(!valid(broken));
    broken = dev; broken.receipts.push_back({broken.week,LLONG_MAX}); CHECK(!valid(broken));
    broken = won; broken.completed = -1; CHECK(!valid(broken));
    broken = won; broken.businesses.push_back(broken.businesses[0]); CHECK(!valid(broken));
    std::cout << "OK: " << sectors().size() << " industry challenges, cash flow, expansion and sandbox.\n";
}
