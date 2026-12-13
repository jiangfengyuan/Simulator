#include "codec.hpp"
#include "engine.hpp"

#include <limits>
#include <type_traits>

namespace world {
namespace {
// A versioned value stream. Never persist padding, pointers, host endianness or
// SDL objects. Both directions visit exactly the same fields in the same order.
class Archive {
    const std::string* in=nullptr;
    std::size_t pos=0;
    using Unsigned=std::uint64_t;
    void var(Unsigned& x) {
        if(!in) {
            auto v=x;
            while(v>=128) {out.push_back(char((v&127)|128));v>>=7;}
            out.push_back(char(v));
        } else {
            x=0;
            for(unsigned shift=0;shift<64;shift+=7) {
                engine::require(pos<in->size(),"存档截断");
                unsigned char b=static_cast<unsigned char>((*in)[pos++]);
                engine::require(shift<63 || b<=1,"存档整数越界");
                x|=Unsigned(b&127)<<shift;
                if(b<128) return;
            }
            throw std::invalid_argument("存档编码无效");
        }
    }
    template<class T> void one(T& value) {
        const auto n=static_cast<Amount>(value);
        Unsigned code=n>=0?Unsigned(n)*2:Unsigned(-(n+1))*2+1;
        var(code);
        if(!in) return;
        const Amount signedValue=(code&1)?-Amount(code/2)-1:Amount(code/2);
        using Numeric=typename std::conditional<std::is_enum<T>::value,int,T>::type;
        engine::require(signedValue>=Amount(std::numeric_limits<Numeric>::lowest()) &&
                        signedValue<=Amount(std::numeric_limits<Numeric>::max()),"存档数值超出范围");
        value=static_cast<T>(signedValue);
    }
    void one(std::string& value) {
        Unsigned size=value.size();
        var(size);
        engine::require(size<=2048,"存档文字超过上限");
        if(!in) out+=value;
        else {
            engine::require(size<=in->size()-pos,"存档文字截断");
            value.assign(*in,pos,std::size_t(size)); pos+=std::size_t(size);
            engine::require(readable(value,2048),"存档含无效文字");
        }
    }
    void one(Book& b) { for(auto& a:b.balance) one(a); }
    void one(ScenarioSpec& s) { fields(s.year,s.city,s.kind,s.partner,s.mode,s.seed,s.version,s.challenge,s.name); }
    void one(Path& p) {
        fields(p.pressure,p.innovation,p.defaultIndex,p.influence,p.growthShift,p.rateShift,p.fxShift,
               p.techYears,p.jobs,p.entrants,p.failures,p.lastShock,p.branches);
    }
    void one(Unit& u) {
        fields(u.id,u.city,u.kind,u.partner,u.licensed,u.mandated,u.specialistDone,u.institution,
               u.staff,u.skill,u.equipment,u.quality,u.segment,
               u.channel,u.shift,u.price,u.loyalty,u.risk,u.rate,u.term,u.stock,u.demandUsed,u.delivered,
               u.repeated,u.returned,u.authorized,u.resource,u.failures,u.stockCost,u.budget,u.reserve,
               u.spent,u.ads,u.sales,u.outlay,u.assetValue,u.allocatedCapital,u.marketingEnd,u.lastManaged,u.stopUntil);
    }
    void one(Job& j) {
        fields(j.id,j.site,j.kind,j.client,j.units,j.output,j.staff,j.partner,j.term,j.risk,j.rate,j.quality,
               j.renewals,j.extensions,j.starter,j.delegated,j.mandated,j.stage,j.signedAt,j.started,j.due,j.duration,
               j.price,j.cost,j.gross,j.fee,j.foreign,j.reserve,j.principal,j.advance,j.exposure,j.received,
               j.loss,j.funding,j.service,j.chance);
    }
    void one(Bill& b) {fields(b.site,b.supplier,b.due,b.amount);}
    void one(Firm& f) {
        fields(f.id,f.city,f.kind,f.role,f.employees,f.lots,f.quality,f.price,f.equityShare,
               f.supplier,f.customer,f.defaults,f.generation,f.contracts,f.insolvent,f.stakeCost,
               f.lastSales,f.lastResult,f.contracted,f.book);
    }
    void one(Entry& e) {fields(e.time,e.site,e.job,e.debit,e.credit,e.value,e.memo);}
    void one(Summary& r) {fields(r.time,r.sales,r.profit,r.cash,r.change,r.operating,r.investing,r.financing,r.completed);}
    void one(Event& e) {fields(e.time,e.note);}
    void one(LocalPath& v) {fields(v.city,v.path);}
    void one(Venture& v) {fields(v.city,v.kind,v.entered,v.ready,v.ended,v.cost,v.paid,v.book);}
    void one(Earnings& v) {fields(v.city,v.kind,v.due,v.local,v.scale);}
    void one(StockLot& v) {fields(v.received,v.grade,v.units,v.cost);}
    void one(Campaign& v) {fields(v.end,v.segment,v.cost);}
    void one(OutletTotals& v) {
        fields(v.sales,v.costs,v.receipts,v.marketing,v.attributed,v.shipped,v.returning,v.completed);
    }
    template<class T> void sequence(std::vector<T>& entries,std::size_t max) {
        Unsigned n=entries.size();var(n);
        engine::require(n<=max,"存档记录数超出上限");
        if(in) entries.resize(std::size_t(n));
        for(auto& entry:entries) one(entry);
    }
    template<class... T> void fields(T&... values) {
        int ordered[]={0, (one(values),0)...}; (void)ordered;
    }
public:
    std::string out;
    explicit Archive(const std::string* data=nullptr):in(data) {if(!in) out.reserve(120000);}
    void visit(World& w) {
        fields(w.spec,w.now,w.foundedAt,w.restrictedUntil,w.rescueDue,w.revision,w.nextJob,w.failures,
               w.ownerShare,w.completed,w.dailyJobs,w.credit,w.bankrupt,w.challengeDone,w.won,w.rescued,
               w.lender,w.opening,w.openingIncome,w.openingProfit,w.monthProfit,w.initial,w.rescue,
               w.interestRest,w.capex,w.financeFlow,w.bookScale,w.attentionJob,w.attention,w.path,w.book);
        sequence(w.sites,128);sequence(w.jobs,MaxOpenJobs);sequence(w.bills,w.spec.version>=3?MaxBills:1024);
        sequence(w.firms,CityCount*3);
        sequence(w.ledger,256);sequence(w.days,90);sequence(w.events,64);sequence(w.branches,64);
        // v1 ends here. Preserve its byte order so a read-only import can
        // validate the clock and all financial claims before conversion.
        engine::require(w.spec.version>=1 && w.spec.version<=DataVersion,"历史数据版本不支持");
        if(w.spec.version>=2) {
            fields(w.primary,w.migrated);
            for(auto& u:w.sites)
                fields(u.standing,u.entry,u.entered,u.changed,u.tradeReview,u.threshold,u.ruling);
            sequence(w.otherPaths,CityCount);
            sequence(w.ventures,128);
            sequence(w.earnings,1024);
        }
        if(w.spec.version>=3) {
            fields(w.spec.difficulty,w.legacyChallenge,w.rescueLate,w.receiptMonth,w.priorReceiptMonth,
                   w.customerCash,w.lastMonthCash,w.priorMonthCash);
            for(auto& u:w.sites) {
                sequence(u.lots,256);sequence(u.campaigns,2048);
                for(auto& c:u.customers) fields(c.served,c.regulars,c.sold,c.returning,c.acquiredSales);
                fields(u.payrollStaff,u.overtime,u.creditUnits,u.paidBatches,u.minMargin,u.riskLimit,
                       u.late,u.tradingDays,u.marketingSpend,u.receipts,u.collectedToday,u.notified);
            }
            for(auto& j:w.jobs)
                fields(j.deadline,j.segment,j.skill,j.shift,j.lgd,j.returning,j.promoted,j.hold,j.rated,j.legacy);
            for(auto& bill:w.bills) fields(bill.arrears);
            // Early v3 preview builds ended after the arrears dates.
            if(!in || pos<in->size())
                for(auto& u:w.sites) sequence(u.closes,31);
            else for(auto& u:w.sites) {
                for(const auto& c:u.customers)
                    engine::require(c.acquiredSales>=0 && c.acquiredSales<=MaxAmount,"推广金额异常");
                u.closes.push_back(engine::outletTotals(u));
            }
        }
        engine::require(!in || pos==in->size(),"存档含多余数据");
    }
};
}
std::string dump(const World& w) {
    World copy=w;
    Archive a;
    a.visit(copy);
    return std::move(a.out);
}
namespace engine {
World unpack(const std::string& bytes) {
    World w;
    Archive a(&bytes);
    a.visit(w);
    return w;
}
std::uint64_t checksum(const std::string& bytes) {
    std::uint64_t h=14695981039346656037ULL;
    for(unsigned char c:bytes) {h^=c;h*=1099511628211ULL;}
    return h;
}
}
std::uint64_t digest(const World& w) {return engine::checksum(dump(w));}
std::uint64_t outcomeDigest(const World& w) {
    // The SQLite compare-and-swap token counts writes, including sub-event
    // clock updates. It is not a player decision or part of the economy.
    World copy=w;
    copy.revision=0;
    Archive a;
    a.visit(copy);
    return engine::checksum(a.out);
}
} // namespace world
