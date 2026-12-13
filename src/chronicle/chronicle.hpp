#pragma once

#include "../world/catalog.hpp"

// All dates here use YYYYMMDD in the simulation's civil calendar. Intervals
// are half-open; a fact with only a year is applied after the year closes.
namespace world { namespace chronicle {
enum class Action { Local, Goods, Services, Branch, Joint, Stake, Acquire,
                    Fx, Remit, Exit, Licence, Mandate, Funding, Count };
enum class Status { Open, Conditional, Restricted, Unverified, Unsettled, Inapplicable, Reserved };
struct Decision {
    Status status;
    const char *id, *form, *condition, *sources;
    int begin=0, end=0;
    bool allowed() const {return status==Status::Open || status==Status::Conditional;}
    std::string reason() const;
};
struct Era {
    int id, start, end, category;
    const char *name, *detail, *sources;
};
struct Change {
    int scope, from, published, until, kinds;
    int reach, credit, delay, talent;
    const char *id, *observed, *axis, *fact, *effect, *sources;
};
struct Conditions {
    int people=0, counted=0, reach=0, credit=0, delay=0, talent=0, cluster=0;
    int transport=0, openDays=0, internet=-1, scaleCap=6;
    const char *populationScope="", *populationSource="", *openSource="";
    std::string drivers;
};
struct Dossier {
    int year;
    unsigned mask;
    const char *facts[6], *sources;
};
struct Source {
    const char *id, *grade, *title, *locator, *url;
};
struct UnitPeriod {
    int id,since;
    const char *book,*cash;
    Amount scale;
    int estimate,gap;
    const char *sources;
};
const UnitPeriod& accountingUnit(int id,Tick t);
Amount v1Scale(int id,int year);
int dayKey(Tick t);
Tick moment(int key);
bool boundary(Tick midnight);
std::string civil(int key);
const char* actionName(Action action);
const char* statusName(Status status);
Action actionKey(const std::string& name);
bool member(int cityId,Tick t); // EU single market, including transition through 2020
const Era* era(int cityId,Tick t);
bool settled(int cityId,Tick t);
bool reserved(int id);
const char* selection(int id);
// Archives and existing contracts follow the historical jurisdiction.
// New orders, launches, and investments must pass evaluate()/trade().
Decision historicalDecision(int origin,int target,Tick t,int kind,Action action);
Decision historicalTrade(int home,int partner,Tick t,int kind);
Decision evaluate(int origin,int target,Tick t,int kind,Action action);
Decision trade(int home,int partner,Tick t,int kind);
std::string denial(const Decision& decision);
std::string restriction(int cityId,Tick t,int kind);
std::string formName(int cityId,Tick t,int kind);
std::vector<const Change*> timeline(int id,Tick t,int kind=-1,bool announced=true);
std::vector<const Change*> changesOn(int id,Tick t,int kind=-1,bool announced=true);
Conditions conditions(int id,Tick t,int kind,bool explain=false);
int processingDays(int id,Tick t,int kind,bool foreign);
const Dossier& snapshot(int id,Tick t);
const Source* source(const std::string& key);
std::vector<std::string> citations(const std::string& codes,bool urls);
std::vector<std::string> dossier(int id,Tick t,int kind,bool verbose=false);
std::vector<std::string> rights(int origin,int target,Tick t,int kind);
std::vector<std::string> history(int id,Tick t,int kind=-1,bool verbose=false);
const char* marketKey(int id,Tick t);
const char* historicalMarket(int id,Tick t);
const char* historicalName(int id,Tick t);
bool alias(int id,const std::string& name,bool exact);
} } // namespace world::chronicle
