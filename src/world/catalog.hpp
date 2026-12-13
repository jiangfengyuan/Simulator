#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace world {
using Amount = std::int64_t; // hundredths of a functional unit, including fractional accruals
using Tick = std::int64_t;   // 15 minutes, epoch 1900-01-01
constexpr int Day = 96;
constexpr int CityCount = 426;
constexpr int DataVersion = 3;
constexpr Amount MaxAmount = 4000000000000000LL;
constexpr int Years[] = {1920, 1950, 1970, 1990, 2001, 2010};

struct Date { int year, month, day, hour, minute; };
Tick at(int year, int month=1, int day=1, int hour=0, int minute=0);
Date date(Tick t);
std::string stamp(Tick t, bool withTime=true);
Tick nextMonth(Tick t);
Tick nextClose(Tick t);
std::string number(Amount amount, int places=2);
std::string pct(int basisPoints);
int bounded(int n, int low, int high);
Amount ratio(Amount a, Amount b, Amount divisor); // nearest, ties away from zero
std::uint32_t mix(std::uint32_t seed, std::uint32_t a, std::uint32_t b);
bool readable(const std::string& text, std::size_t bytes);

struct City {
    int id;
    const char *name, *english, *region, *iso, *currency, *traits;
    int continent, geoId, lat, lon, size;
};
const City& city(int id);
const char* continent(int id);
const char* cityName(int id, Tick t);
std::vector<int> search(const std::string& text, int continent=-1, const std::string& iso={});
int findCity(const std::string& text);
int distanceKm(int from,int to);
std::string cityStatus(int id,Tick t);
bool sameMarket(int a, int b, Tick t);
const char* marketName(int id, Tick t);

enum Kind {
    Farm, Mine, Factory, Power, Water, Build, Wholesale, Retail, Freight, Food, Hotel,
    Software, Telecom, Bank, Property, Rental, Research, Repair, School, Care, Media,
    Sports, Broker, Fund, RouteCount
};
struct Route {
    const char *key, *industry, *business, *customer, *product, *unit;
    const char *work, *handover, *risk, *lever;
    int cost, price;   // comparison basket in hundredths of a model unit
    int hours, lot, term, elasticity; // term in days, elasticity in percent
    int start, capitalDays;
    const char* starter;
};
const Route& route(int id);
int findRoute(const std::string& key);
bool financial(int kind);
bool stockBased(int kind);
bool perishables(int kind);
bool recurring(int kind);
bool shipment(int kind);
bool highBarrier(int kind);
const char* form(int cityId,Tick t,int kind,bool licensed);
enum class Mode { Local, Mainland, CrossBorder };
enum class Difficulty { Standard, Realistic };
struct ScenarioSpec {
    int year=2010, city=3, kind=Retail, partner=0;
    Mode mode=Mode::Mainland;
    std::uint32_t seed=7;
    int version=DataVersion;
    bool challenge=false;
    std::string name;
    Difficulty difficulty=Difficulty::Standard;
};
struct Path {
    int pressure=0, innovation=0, defaultIndex=0, influence=0;
    int growthShift=0, rateShift=0, fxShift=0, techYears=0;
    int jobs=0, entrants=0, failures=0;
    int lastShock=0, branches=0;
};
std::string eligibility(int id,Tick now,int kind,const Path& path={});
std::string validateScenario(const ScenarioSpec& spec);
std::string validateRecordedScenario(const ScenarioSpec& spec);
std::string tradeStatus(int home,int target,Tick now,int kind);
struct Currency {
    std::string book, cash;
    // Local units per common unit after redenomination, in millionths.
    Amount scale=1000000;
    bool estimated=false;
};
Currency currency(int id,Tick now);
enum Source { FxRecord=1, LendingRecord=2, InflationRecord=4, GrowthRecord=8,
              IncomeRecord=16, PolicyRecord=32, Maddison=64, Simulated=128, FxMonthly=256 };
struct Economy {
    int sources=0, policy=0, lending=0, inflation=0, growth=0, income=0;
    int baseRate=0, baseGrowth=0;
    Amount fx=0, baseFx=0; // annual cost anchor, local units per USD * 1 million
    Amount spot=0, baseSpot=0; // trade and collection, last closed month or fallback
    int populationK=0, referenceYear=0;
    Currency money;
};
Economy economy(int id,Tick t,const Path& path={});
struct Market {
    Economy econ;
    int reach=0, competition=0, talent=0, cluster=0, transport=0, tax=0;
    int rentIndex=0, wageIndex=0, unitIndex=0;
    int historicalDelay=0, cityPopulation=0, populationYear=0, scale=0;
    Amount wage=0, rent=0, input=0, price=0, capital=0;
};
Market market(int id,Tick t,int kind,const Path& path={});
std::string sourceName(const Economy& e,int flag);
std::string provenance(const Economy& e);
std::string currencyName(int id,Tick now);
struct Border {
    int transitHours=0, duty=0, fee=0, agency=0;
    int charges() const {return duty+fee+agency;}
    Amount rate=1000000; // foreign amount * rate / 1e6 = home amount
};
Border border(int home,int target,Tick now,int kind,const Path& path={});
} // namespace world
