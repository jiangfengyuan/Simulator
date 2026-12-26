#include "engine.hpp"
#include "codec.hpp"
#include "sqlite_store.hpp"
#include <atomic>

namespace world {
namespace {
using engine::require;
std::atomic<std::uint64_t> nextSession{1};
constexpr int AppId=0x574f5231;
constexpr int MaxBlob=8*1024*1024;
struct Statement {
    sqlite3* db;
    sqlite3_stmt* stmt=nullptr;
    Statement(sqlite3* handle,const char* sql):db(handle) {
        if(sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr)!=SQLITE_OK) throw std::runtime_error(dbpath::message(db));
    }
    ~Statement() {sqlite3_finalize(stmt);}
    Statement(const Statement&)=delete;
    bool row() {
        const int rc=sqlite3_step(stmt);
        if(rc!=SQLITE_ROW && rc!=SQLITE_DONE) throw std::runtime_error(dbpath::message(db));
        return rc==SQLITE_ROW;
    }
    void value(int column,Amount n) {
        if(sqlite3_bind_int64(stmt,column,n)!=SQLITE_OK) throw std::runtime_error(sqlite3_errmsg(db));
    }
    void bytes(int column,const std::string& data) {
        require(data.size()<MaxBlob && sqlite3_bind_blob(stmt,column,data.data(),int(data.size()),SQLITE_TRANSIENT)==SQLITE_OK,
            "存档数据超过上限或写入失败");
    }
    Amount integer(int column) {
        require(sqlite3_column_type(stmt,column)==SQLITE_INTEGER,"存档版本或时刻无效");
        return sqlite3_column_int64(stmt,column);
    }
    std::string blob(int column) {
        require(sqlite3_column_type(stmt,column)==SQLITE_BLOB,"存档内容类型无效");
        const auto size=sqlite3_column_bytes(stmt,column);
        const auto* addr=static_cast<const char*>(sqlite3_column_blob(stmt,column));
        require(addr && size>0 && size<MaxBlob,"快照长度无效");
        return std::string(addr,std::size_t(size));
    }
};
bool same(const Command& a,const Command& b) {
    return a.op==b.op && a.target==b.target && a.option==b.option && a.site==b.site &&
           a.value==b.value && a.text==b.text;
}
void verify(const World& w) {
    std::string error;
    if(!check(w,error)) throw std::runtime_error(error);
}
template<class F> bool safely(std::string& error,F f) {
    error.clear();
    try {f();return true;} catch(const std::exception& problem) {error=problem.what();return false;}
}
}
struct Session::Store : dbpath::Connection {
    std::string uuid;
    Amount fingerprint=0;
    Amount dataVersion=0;
    bool stale=false;
    explicit Store(const std::string& path,bool readOnly=false)
        : Connection(path,!readOnly,1500,MaxBlob) {}
    Amount scalar(const char* sql) {
        Statement s(handle,sql);require(s.row(),"存档元数据缺失");return s.integer(0);
    }
    void requireCurrent(bool current=true) {
        if(!current) stale=true;
        require(!stale,"存档已更新、移动或被替换，请重新打开");
    }
    template<class F> void transaction(bool write,F work) {
        requireCurrent(!stale && matchesFile());
        sql(write ? "BEGIN IMMEDIATE" : "BEGIN");
        try {work();sql("COMMIT");}
        catch(...) {sqlite3_exec(handle,"ROLLBACK",nullptr,nullptr,nullptr);throw;}
    }
    static Amount tag(const std::string& bytes) {
        return Amount(engine::checksum(bytes)&0x7fffffffffffffffULL);
    }
    World read(bool recheck=false) {
        World result;
        transaction(false,[&]{result=readSnapshot(recheck);});
        return result;
    }
    void checkVersion() {
        // Only commits on other connections change this value. Check inside
        // the transaction, including clock-only saves and branch creation.
        requireCurrent(scalar("PRAGMA data_version")==dataVersion);
    }
    World readSnapshot(bool recheck) {
        const auto schema=scalar("PRAGMA user_version");
        if(recheck) checkVersion();
        else dataVersion=scalar("PRAGMA data_version");
        require(scalar("PRAGMA application_id")==AppId && schema>=1 && schema<=DataVersion,
                "仅支持新版世界存档。旧存档请在旧版客户端打开。");
        require(scalar("SELECT count(*) FROM sqlite_schema WHERE name NOT GLOB 'sqlite_*'")==2 &&
                scalar("SELECT count(*) FROM pragma_table_list WHERE schema='main' AND type='table' AND strict=1 "
                       "AND ((name='clock' AND ncol=4) OR (name='snapshot' AND ncol=3))")==2,
                "存档结构无效");
        require(!scalar("SELECT EXISTS(SELECT 1 FROM clock LIMIT 1 OFFSET 1) OR "
                        "EXISTS(SELECT 1 FROM snapshot LIMIT 1 OFFSET 1)"),"世界存档含有重复记录");
        Statement s(handle,"SELECT uuid,revision,tick,payload,fingerprint FROM clock JOIN snapshot USING(id) WHERE id=1");
        require(s.row(),"世界快照为空");
        const auto id=s.blob(0);
        const Amount revision=s.integer(1),now=s.integer(2),hash=s.integer(4);
        const auto bytes=s.blob(3);
        require(id.size()==16 && hash==tag(bytes) && !s.row(),"世界快照校验失败");
        if(recheck) requireCurrent(id==uuid && hash==fingerprint);
        World w=engine::unpack(bytes);
        require(schema==w.spec.version,"世界数据与存档版本不一致");
        verify(w);
        // A clock-only update may never jump over a queued event.
        require(revision>=w.revision && revision<100000000000LL && now>=w.now &&
                (now==w.now ? revision==w.revision :
                 revision>w.revision && now<nextEvent(w) && w.attention.empty() && !w.bankrupt &&
                 !pendingDecision(w) && !closingOnly(w)),
                "世界时钟与快照不一致");
        if(!recheck) {uuid=id;fingerprint=hash;}
        w.revision=revision;w.now=now;
        return w;
    }
    static void publish(const std::string& path,const World& w) {
        verify(w);
        require(w.spec.version==DataVersion,"只可写入当前数据版本");
        dbpath::Temp file(path);
        dbpath::requireNoSidecars(file.name);
        {
            Store s(file.name);
            s.transaction(true,[&]{
                s.sql("PRAGMA application_id=0x574f5231; PRAGMA user_version=3;"
                      "CREATE TABLE clock(id INTEGER PRIMARY KEY CHECK(id=1),uuid BLOB NOT NULL,"
                      "revision INTEGER NOT NULL,tick INTEGER NOT NULL) STRICT;"
                      "CREATE TABLE snapshot(id INTEGER PRIMARY KEY CHECK(id=1),payload BLOB NOT NULL,"
                      "fingerprint INTEGER NOT NULL) STRICT;");
                Statement metadata(s.handle,"INSERT INTO clock VALUES(1,randomblob(16),?,?)");
                metadata.value(1,w.revision);metadata.value(2,w.now);metadata.row();
                Statement snapshot(s.handle,"INSERT INTO snapshot VALUES(1,?,?)");
                const auto payload=dump(w);
                snapshot.bytes(1,payload);snapshot.value(2,tag(payload));snapshot.row();
            });
            require(digest(s.read())==digest(w),"新档复读校验失败");
        }
        file.publish(path);
    }
    void persist(const World& old,Tick next,const World* updated) {
        std::string payload;
        if(updated) payload=dump(*updated);
        const auto hash=updated?tag(payload):fingerprint;
        transaction(true,[&]{
            checkVersion();
            Statement t(handle,"UPDATE clock SET tick=?,revision=revision+1 WHERE id=1 AND uuid=? AND revision=? AND tick=?"
                           " AND (SELECT fingerprint FROM snapshot WHERE id=1)=?");
            t.value(1,next);t.bytes(2,uuid);t.value(3,old.revision);t.value(4,old.now);t.value(5,fingerprint);
            requireCurrent(!t.row() && sqlite3_changes(handle)==1);
            if(updated) {
                Statement s(handle,"UPDATE snapshot SET payload=?,fingerprint=? WHERE id=1");
                s.bytes(1,payload);s.value(2,hash);
                require(!s.row() && sqlite3_changes(handle)==1,"保存快照失败");
            }
        });
        fingerprint=hash;
    }
};
namespace {
std::string copyPath(const std::string& path) {
    const auto pos=path.find_last_of("/\\");
    const auto dir=pos==std::string::npos?std::string():path.substr(0,pos+1);
    auto file=path.substr(dir.size());
    if(file.size()>=8 && file.substr(file.size()-8)==".sqlite3") file.resize(file.size()-8);
    for(int i=1;i<=999;++i) {
        const auto suffix="-v"+std::to_string(DataVersion)+(i==1?"":"-"+std::to_string(i));
        const auto prefix=file.compare(0,6,"world-")==0?6:0;
        const auto dest=dir+file.substr(0,prefix+48-suffix.size())+suffix+".sqlite3";
#ifdef _WIN32
        if(GetFileAttributesW(dbpath::widePath(dest).c_str())==INVALID_FILE_ATTRIBUTES &&
           GetLastError()==ERROR_FILE_NOT_FOUND) return dest;
#else
        struct stat info{};
        if(lstat(dest.c_str(),&info)!=0 && errno==ENOENT) return dest;
#endif
    }
    throw std::runtime_error("没有空闲的升级副本名称，原档保持不变");
}
void upgrade(World& w) {
    const int from=w.spec.version;
    w.spec.version=DataVersion;
    w.migrated=true;
    w.legacyChallenge=w.spec.challenge;
    // Opening denominations can change with corrected historical coverage.
    // Preserve every raw ledger entry, including obligations and open jobs.
    const auto scale=currency(w.spec.city,at(w.spec.year)).scale;
    if(w.bookScale!=scale) {
        engine::note(w,"起点币种资料已修订，按新版起点单位继续记账，原始账项数额不变。");
        w.bookScale=scale;
    }
    for(auto& u:w.sites) {
        // v1/v2 did not track purchase grades. Preserve value and quantity.
        // Only existing signed orders can consume this stock above standard.
        if(u.stock) u.lots.push_back({w.now,1,u.stock,u.stockCost});
        const auto ad=u.ads;
        u.ads=0;
        if(ad && u.marketingEnd>w.now) engine::addCampaign(u,u.marketingEnd,u.segment,ad);
        else u.marketingEnd=0;
        u.customers[u.segment].served=u.demandUsed;
        u.paidBatches=u.delivered;
        u.payrollStaff=u.staff;
        u.closes.push_back(engine::outletTotals(u));
        if(from>=2) continue;
        u.entered=u.id==1?w.foundedAt:w.now;
        if(u.id!=1) {
            u.entry=Establishment::Branch;
            if(u.city!=w.spec.city) engine::localPath(w,u.city).jobs+=u.staff;
        }
        u.threshold=std::max<Amount>(0,u.sales-u.outlay);
    }
    for(auto& j:w.jobs) {
        auto& u=engine::unit(w,j.site);
        j.legacy=true;j.skill=u.skill;j.shift=u.shift;j.segment=u.segment;
        if(j.stage==Stage::Inbound) j.quality=1;
        if(engine::beforeDelivery(j.stage)) {
            j.hold=j.fee;
            if(j.stage==Stage::Accepted && !stockBased(j.kind)) j.hold+=j.cost;
            if(j.kind==Bank && !j.starter && !j.mandated) j.hold+=j.principal;
        }
        if(j.stage==Stage::Working && j.shift) u.overtime=u.staff;
    }
    engine::note(w,"从第 "+std::to_string(from)+" 版只读导入。原账与已签合同保留，旧库存按标准品登记。");
    if(w.legacyChallenge) engine::note(w,"本局按原来的 26 周挑战规则判定。");
    if(from==1) engine::inspectHistory(w,true);
    verify(w);
}
}
Session::Session()=default;
Session::~Session()=default;
bool Session::needsReload() const {return store_ && store_->stale;}
bool Session::open(const std::string& path,std::string& error) {
    return safely(error,[&]{
        auto active=path;
        {
            Store inspect(path,true);
            require(inspect.scalar("PRAGMA application_id")==AppId,"仅支持经营世界存档，原文件保持不变");
            if(inspect.scalar("PRAGMA user_version")<DataVersion) {
                // This connection is read-only. A snapshot with an independent
                // UUID is verified and published without overwriting any file.
                World original=inspect.read();
                upgrade(original);
                active=copyPath(path);
                Store::publish(active,original);
            }
        }
        auto store=std::unique_ptr<Store>(new Store(active));
        World found=store->read();
        require(found.spec.version==DataVersion,"升级时源文件已变更，请重新读取");
        store_=std::move(store);state_=std::move(found);path_=active;
        session_=nextSession++;
    });
}
bool Session::create(const ScenarioSpec& spec,const std::string& path,std::string& error) {
    if(!safely(error,[&]{Store::publish(path,world::create(spec));})) return false;
    return open(path,error);
}
bool Session::forkTo(const std::string& path,std::string& error) const {
    return safely(error,[&]{
        require(loaded(),"尚未打开世界");
        const auto current=store_->read(true);
        store_->requireCurrent(digest(current)==digest(state_));
        Store::publish(path,state_);
    });
}
Preview Session::preview(const Command& cmd) const {
    Preview p;
    p.command=cmd;p.validated=cmd;
    p.revision=state_.revision;
    p.before=state_.book.cash();p.after=p.before;
    p.allowed=safely(p.reason,[&]{
        require(loaded(),"尚未打开世界");
        store_->requireCurrent();
        auto copy=state_;
        p.effect=engine::executeDraft(copy,cmd);
        verify(copy);
        p.after=copy.book.cash();
        p.profit=copy.book.profit()-state_.book.profit();
        p.session=session_;
    });
    return p;
}
bool Session::save(World& next,std::string& error) {
    return safely(error,[&]{
        next.revision=state_.revision+1;
        verify(next);
        store_->persist(state_,next.now,&next);
        state_=std::move(next);
    });
}
bool Session::commit(const Preview& p,std::string& error) {
    World copy;
    if(!safely(error,[&]{
        require(loaded() && p.allowed && p.session==session_ && p.revision==state_.revision &&
                same(p.command,p.validated),"预览已失效，请重新查看");
        store_->requireCurrent();
        copy=state_;
        engine::executeDraft(copy,p.validated);
    })) return false;
    return save(copy,error);
}
bool Session::advanceTo(Tick target,std::int64_t expected,std::string& error) {
    if(!loaded() || expected!=state_.revision) {error="世界时钟已变化，请刷新";return false;}
    if(needsReload()) {error="存档已有变化，请重新打开";return false;}
    if(!state_.bankrupt && !pendingDecision(state_) && !closingOnly(state_) &&
       state_.attention.empty() && target>state_.now && target<nextEvent(state_) &&
       target<at(2401) && expected<99999999999LL) {
        return safely(error,[&]{
            store_->persist(state_,target,nullptr);
            state_.now=target; ++state_.revision;
        });
    }
    World copy;
    if(!safely(error,[&]{copy=state_;advance(copy,target);})) return false;
    return save(copy,error);
}
} // namespace world
