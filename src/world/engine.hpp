#pragma once
#include "world.hpp"
#include "../chronicle/chronicle.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace world {
namespace engine {
using std::to_string;
inline void require(bool ok,const std::string& why) { if(!ok) throw std::invalid_argument(why); }
inline void need(const std::string& blocked) { if(!blocked.empty()) throw std::invalid_argument(blocked); }
inline Unit& unit(World& w,int id) {
    require(site(w,id)!=nullptr,"未知经营网点");
    return w.sites[id-1];
}
inline Job& active(World& w,int id) {
    for(auto& j:w.jobs) if(j.id==id) return j;
    throw std::invalid_argument("这笔业务已结束或不存在");
}
inline Firm& actor(World& w,int id) {
    require(firm(w,id)!=nullptr,"未知企业");
    return w.firms[id-1];
}
template<class T> void append(std::vector<T>& v,T value,std::size_t max) {
    if(v.size()>=max) v.erase(v.begin(),v.begin()+(v.size()-max+1));
    v.push_back(std::move(value));
}
void note(World&,const std::string&);
void notice(World&,const std::string&,int jobId=0);
void pay(World&,int siteId,int jobId,int debit,int credit,Amount amount,const std::string& desc);
void logArrears(World&,int siteId,int creditor,Amount amount);
void settleCost(World&,int siteId,int account,Amount amount,const std::string& label,int lender=0);
void closeDay(World&);
void month(World&);
void seedFirms(World&);
void marketCycle(World&);
void openFirms(World&,int cityId);
void syncCity(World&,Unit& u);
void supply(Firm&,int count,Amount price,bool invoice);
void receive(Firm&,Amount value);
Amount businessValue(const Firm&);
void debtorPays(Firm&,Amount amount);
void adjustHistory(World&);
Path& localPath(World&,int city);
void inspectHistory(World&,bool upgrade=false);
void checkAction(const World&,const Command&,const Unit&);
void payDividend(World&,int city,int kind,Amount amount,const std::string& memo);
void distribute(World&);
void ventureMonth(World&);
std::string respond(World&,const Command&);
std::string partnership(World&,const Command&);
void handleJob(World&,Unit&,Job&,Op op,bool manager);
void onEvent(World&,Unit&,Job&);
void runManagers(World&);
std::string perform(World&,const Command&,bool manager);
// Mutates a disposable session draft. Callers discard the draft on failure.
std::string executeDraft(World&,const Command&);
void orderBills(World&);
OutletTotals outletTotals(const Unit&);
void compact(World&);
Amount baseAmount(const World&,int cityId,Amount local);
Amount foreignAmount(const World&,int cityId,Amount local);
void releaseReservation(World&,Job&);
void accept(World&,Unit&,int count,bool manager);
void financeDelivery(World&,Unit&,Job&);
void financeEvent(World&,Unit&,Job&);
void resolveLoan(World&,Unit&,Job&,Op);
void complete(World&,Unit&,Job&);
void collect(World&,Unit&,Job&,Op);
std::string corporate(World&,const Command&);
void invoice(World&,Unit&,Job&);
void clearAttention(World&,int id);
int capacity(const Unit&);
int clientCapacity(const Unit&);
int clientsInService(const World&,int siteId);
int staffing(const World&,int siteId);
int partnerId(const Unit& u);
int orderSize(const Unit& u);
bool customerIsFirm(const Unit& u);
bool starting(const Unit& u);
bool needsStock(const Unit& u);
void receiveStock(Unit&,Tick time,int grade,int count,Amount cost);
Amount takeStock(Unit&,int grade,int count);
Amount existingCost(const Unit&,int grade,int count);
void addCampaign(Unit&,Tick end,int segment,Amount cost);
void expireCampaigns(Unit&,Tick now);
Amount activeAds(const Unit&,Tick now,int segment);
Tick finishAt(Tick start,Tick work,int kind,bool starter,int shift);
bool datedBooking(int kind);
bool beforeDelivery(Stage);
void expireOrders(World&);
void recognizeCustomer(World&,Unit&,Job&,Amount amount);
void recordSale(Unit&,const Job&);
void recordRenewal(Unit&,const Job&);
void closeCustomers(World&,Unit&);
void closeCredit(World&);
void evaluateChallenge(World&);
void checkSolvency(World&);
void resetCashHistory(World&);
Amount outstandingCommitments(const World&,int site=0);
Amount linkedPurchase(const World&,const Unit&,bool alternate);
std::string policyNotice(int site);
Adjustment fasterSettlement(const World&,const Unit&,const Quote&,bool weekly);
Amount cashPlan(const World&,Tick until);
bool viable(const World&,int id,const Quote&);
std::string delegationBlock(const World&,const Unit&,const Quote&);
std::string position(const World&,Unit&,int segment);
int operatingRate(int kind);
int variableRate(int kind);
Quote offerFor(const World&,const Unit&,int count);
} // namespace engine
} // namespace world
