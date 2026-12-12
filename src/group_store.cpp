#include "group_store.hpp"
#include "save.hpp"
#include <sqlite3.h>
#include <atomic>
#include <cerrno>
#include <climits>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <utility>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
using std::string;
using Error = std::runtime_error;
constexpr int appId = 0x47525032;
constexpr int maxRows = 1000000;
void require(bool ok, const char* message) { if (!ok) throw Error(message); }
void check(int code, sqlite3* db) {
    if (code != SQLITE_OK) throw Error(db ? sqlite3_errmsg(db) : sqlite3_errstr(code));
}
void pathOK(const string& p) {
    require(!p.empty() && p.size() < 32768 && p.find('\0') == string::npos,
            "存档路径无效。");
}

struct DB {
    sqlite3* h = nullptr;
    DB(const string& p, bool writable) {
        pathOK(p);
        int rc = sqlite3_open_v2(p.c_str(), &h, SQLITE_OPEN_PRIVATECACHE |
                                 (writable ? SQLITE_OPEN_READWRITE : SQLITE_OPEN_READONLY), nullptr);
        if (rc != SQLITE_OK) {
            string msg = h ? sqlite3_errmsg(h) : sqlite3_errstr(rc);
            sqlite3_close(h); throw Error(msg);
        }
        sqlite3_busy_timeout(h, 1800);
        sqlite3_limit(h, SQLITE_LIMIT_LENGTH, 1024 * 1024);
        sqlite3_db_config(h, SQLITE_DBCONFIG_DEFENSIVE, 1, nullptr);
        sqlite3_db_config(h, SQLITE_DBCONFIG_TRUSTED_SCHEMA, 0, nullptr);
    }
    DB(const DB&) = delete;
    ~DB() { sqlite3_close(h); }
    void sql(const char* query) { check(sqlite3_exec(h, query, nullptr, nullptr, nullptr), h); }
};
struct Stmt {
    sqlite3_stmt* s = nullptr;
    int columns = 0;
    DB& db;
    Stmt(DB& d, const string& sql) : db(d) {
        check(sqlite3_prepare_v2(d.h, sql.c_str(), -1, &s, nullptr), d.h);
        columns = sqlite3_column_count(s);
    }
    Stmt(const Stmt&) = delete;
    ~Stmt() { sqlite3_finalize(s); }
    bool next() {
        int rc = sqlite3_step(s);
        if (rc == SQLITE_ROW) return true;
        if (rc == SQLITE_DONE) return false;
        check(rc, db.h); return false;
    }
    void done() { require(!next(), "数据库写入未完成。"); }
    void reset() { check(sqlite3_reset(s), db.h); }
    void bind(int i, long long n) { check(sqlite3_bind_int64(s, i, n), db.h); }
    void bind(int i, const string& t) {
        require(t.size() <= 16384 && t.find('\0') == string::npos, "存档字段过长或含空字符。");
        check(sqlite3_bind_text(s, i, t.c_str(), static_cast<int>(t.size()), SQLITE_TRANSIENT), db.h);
    }
    int type(int i) {
        require(i >= 0 && i < columns, "存档缺少必要字段。");
        return sqlite3_column_type(s, i);
    }
    long long number(int i) {
        require(type(i) == SQLITE_INTEGER, "存档数值类型无效。");
        return sqlite3_column_int64(s, i);
    }
};
long long scalar(DB& db, const char* sql) {
    Stmt q(db,sql); require(q.next(), "存档缺少必要记录。");
    long long n = q.number(0); require(!q.next(), "存档存在重复记录。"); return n;
}
struct Tx {
    DB& db;
    bool committed = false;
    Tx(DB& d, bool write) : db(d) { db.sql(write ? "BEGIN IMMEDIATE" : "BEGIN"); }
    void commit() { db.sql("COMMIT"); committed = true; }
    ~Tx() { if (!committed) sqlite3_exec(db.h,"ROLLBACK",nullptr,nullptr,nullptr); }
};
struct Out {
    Stmt& q;
    int i;
    template<class T> void one(const T& v) { q.bind(++i, static_cast<long long>(v)); }
    void one(const string& v) { q.bind(++i,v); }
    template<class... T> void operator()(const T&... fields) { int unused[] = {0, (one(fields),0)...}; (void)unused; }
};
struct In {
    Stmt& q;
    int i;
    void one(long long& n) { n = q.number(i++); }
    void one(int& n) {
        auto value = q.number(i++); require(value>=INT_MIN && value<=INT_MAX, "存档整数越界。");
        n = static_cast<int>(value);
    }
    void one(bool& b) { auto v=q.number(i++); require(v==0 || v==1, "存档布尔值无效。"); b = v!=0; }
    void one(sim::Mode& m) { int v; one(v); require(v>=0 && v<=2,"无效的模式。"); m=static_cast<sim::Mode>(v); }
    void one(group::Org& o) { int v; one(v); require(v>=0 && v<=2,"无效的组织形式。"); o=static_cast<group::Org>(v); }
    void one(string& t) {
        require(q.type(i)==SQLITE_TEXT,"存档文本类型无效。");
        auto p=sqlite3_column_text(q.s,i);
        int n=sqlite3_column_bytes(q.s,i++);
        require(p && n<=16384 && !std::memchr(p,0,static_cast<std::size_t>(n)), "存档文本无效。");
        t.assign(reinterpret_cast<const char*>(p),static_cast<std::size_t>(n));
    }
    template<class... T> void operator()(T&... fields) { int unused[] = {0,(one(fields),0)...}; (void)unused; }
};
// Compare the already committed prefix of audit, ledger and reports in place.
// Only new rows are written. A stale or edited history never replaces past facts.
struct Compare {
    In in;
    const char* mismatch = "无法修改已经提交的历史。";
    template<class T> void one(const T& v) {
        T old{}; in.one(old); require(old==v, mismatch);
    }
    template<class... T> void operator()(const T&... fields) { int u[]={0,(one(fields),0)...}; (void)u; }
};
struct Meta { template<class IO,class S> void operator()(IO& io,S& s) const {
    io(s.revision,s.week,s.nextCompany,s.nextContract,s.completed,s.market,s.mode,s.ended,s.won,s.historyStart,
       s.ledgerBase,s.auditBase,s.reportBase,s.weekOpening,s.nextPayable);
} };
struct CompanyRow {
    bool includesName;

    template<class IO,class S> void operator()(IO& io,S& x) const {
        io(x.id,x.sector,x.org,x.cash,x.debt,x.stock,x.capacity,x.used,x.ordered,x.approved,x.dismissed,
           x.policy.orders,x.policy.resources,x.policy.finance,x.policy.approval,
           x.policy.priority,x.policy.capacity,x.policy.limit,x.policy.reserve,x.weeklyBudget,x.spent);
        if (includesName) io(x.name);
    }
};
bool hasCompanyNames(DB& db) {
    return scalar(db,"SELECT EXISTS(SELECT 1 FROM pragma_table_info('companies') WHERE name='name')") != 0;
}
struct HoldingRow { template<class IO,class S> void operator()(IO& io,S& x) const { io(x.unit,x.percent); } };
struct ContractRow { template<class IO,class S> void operator()(IO& io,S& x) const {
    io(x.id,x.unit,x.signedWeek,x.deliverWeek,x.due,x.terms.units,x.terms.price,x.terms.advance,
       x.terms.delivery,x.total,x.advance,x.cost,x.delivered,x.legacy,x.resourceUnit,x.reserved,x.rush,x.managerSigned,x.signer);
} };
struct PayableRow { template<class IO,class S> void operator()(IO& io,S& x) const {
    io(x.id,x.unit,x.issuedWeek,x.due,x.units,x.amount);
} };
struct LedgerRow { template<class IO,class S> void operator()(IO& io,S& x) const {
    io(x.week,x.unit,x.other,x.contract,x.kind,x.amount,x.payable);
} };
struct AuditRow { template<class IO,class S> void operator()(IO& io,S& x) const {
    io(x.week,x.unit,x.actor,x.action,x.status,x.reason,x.alternative,x.expected,x.actual,x.contract);
} };
struct ReportRow { template<class IO,class S> void operator()(IO& io,S& x) const {
    io(x.week,x.collected,x.open,x.close,x.receipts,x.expenses,x.interest,x.payablesPaid);
} };

// Compare the active rows under the same transaction as the write or backup.
// Looking at the revision alone misses replacing a file with a different slot.
void verifyOriginal(DB& d,const group::State& original) {
    const char* changed="存档内容已变化，请重新加载。";
    Stmt meta(d,"SELECT * FROM meta");
    require(meta.next() && meta.number(0)==0,changed);
    Compare header{{meta,1},changed};
    Meta{}(header,original);
    require(!meta.next(),changed);
    auto compareRows=[&](const char* table,const auto& rows,auto fields) {
        Stmt q(d,string("SELECT * FROM ")+table+" ORDER BY n");
        long long n=0;
        for(const auto& row:rows) {
            require(q.next() && q.number(0)==n++,changed);
            Compare compare{{q,1},changed};
            fields(compare,row);
        }
        require(!q.next(),changed);
    };
    const bool names=hasCompanyNames(d);
    if(!names) for(const auto& company:original.companies) require(company.name.empty(),changed);
    compareRows("companies",original.companies,CompanyRow{names});
    compareRows("holdings",original.holdings,HoldingRow{});
    compareRows("contracts",original.contracts,ContractRow{});
    compareRows("payables",original.payables,PayableRow{});
}

const char schema[] = R"SQL(
PRAGMA application_id=0x47525032;
PRAGMA user_version=2;
CREATE TABLE rules(id INTEGER PRIMARY KEY CHECK(id=1), name TEXT NOT NULL) STRICT;
INSERT INTO rules VALUES(1,'group-1');
CREATE TABLE meta(n INTEGER PRIMARY KEY CHECK(n=0),revision INTEGER,week INTEGER,next_company INTEGER,
 next_contract INTEGER,completed INTEGER,market INTEGER,mode INTEGER,ended INTEGER,won INTEGER,history_start INTEGER,
 ledger_base INTEGER,audit_base INTEGER,report_base INTEGER,week_opening INTEGER,next_payable INTEGER) STRICT;
CREATE TABLE companies(n INTEGER PRIMARY KEY,id INTEGER UNIQUE,sector TEXT,org INTEGER,cash INTEGER,debt INTEGER,
 stock INTEGER,capacity INTEGER,used INTEGER,ordered INTEGER,approved INTEGER,dismissed INTEGER,
 manager_orders INTEGER,manager_resources INTEGER,manager_finance INTEGER,require_approval INTEGER,
 priority INTEGER,capacity_percent INTEGER,spending_limit INTEGER,reserve INTEGER,weekly_budget INTEGER,spent INTEGER,
 name TEXT NOT NULL DEFAULT '') STRICT;
CREATE TABLE holdings(n INTEGER PRIMARY KEY,unit INTEGER UNIQUE REFERENCES companies(id),percent INTEGER) STRICT;
CREATE TABLE contracts(n INTEGER PRIMARY KEY,id INTEGER UNIQUE,unit INTEGER,signed_week INTEGER,deliver_week INTEGER,
 due INTEGER,units INTEGER,price INTEGER,advance_percent INTEGER,delivery INTEGER,total INTEGER,advance INTEGER,
 cost INTEGER,delivered INTEGER,legacy INTEGER,resource_unit INTEGER,reserved INTEGER,rush INTEGER,manager_signed INTEGER,signer INTEGER NOT NULL) STRICT;
CREATE TABLE contract_archive(n INTEGER PRIMARY KEY,id INTEGER UNIQUE,unit INTEGER,signed_week INTEGER,deliver_week INTEGER,
 due INTEGER,units INTEGER,price INTEGER,advance_percent INTEGER,delivery INTEGER,total INTEGER,advance INTEGER,
 cost INTEGER,delivered INTEGER,legacy INTEGER,resource_unit INTEGER,reserved INTEGER,rush INTEGER,manager_signed INTEGER,signer INTEGER NOT NULL) STRICT;
CREATE TABLE last_closed(n INTEGER PRIMARY KEY,id INTEGER UNIQUE REFERENCES contract_archive(id)) STRICT;
CREATE TABLE payables(n INTEGER PRIMARY KEY,id INTEGER UNIQUE,unit INTEGER REFERENCES companies(id),
 issued_week INTEGER,due INTEGER,units INTEGER,amount INTEGER) STRICT;
CREATE TABLE payable_archive(n INTEGER PRIMARY KEY,id INTEGER UNIQUE,unit INTEGER,
 issued_week INTEGER,due INTEGER,units INTEGER,amount INTEGER) STRICT;
CREATE TABLE ledger(n INTEGER PRIMARY KEY,week INTEGER,unit INTEGER,other INTEGER,contract INTEGER,kind TEXT,amount INTEGER,payable INTEGER) STRICT;
CREATE TABLE audit(n INTEGER PRIMARY KEY,week INTEGER,unit INTEGER,actor TEXT,action TEXT,status TEXT,reason TEXT,
 alternative TEXT,expected INTEGER,actual INTEGER,contract INTEGER) STRICT;
CREATE TABLE reports(n INTEGER PRIMARY KEY,week INTEGER UNIQUE,collected INTEGER,opening INTEGER,closing INTEGER,
 receipts INTEGER,expenses INTEGER,interest INTEGER,payables_paid INTEGER) STRICT;
CREATE INDEX contract_undelivered ON contract_archive(id) WHERE delivered=0;
CREATE INDEX ledger_week ON ledger(week);
CREATE INDEX audit_week ON audit(week);
)SQL";
void identify(DB& d) {
    require(scalar(d,"PRAGMA application_id")==appId && scalar(d,"PRAGMA user_version")==2,
            "不是受支持的集团 SQLite 存档。");
    require(!scalar(d,"SELECT EXISTS(SELECT 1 FROM sqlite_schema WHERE type NOT IN ('table','index'))"),
            "存档含有不支持的数据库对象。");
    require(scalar(d,"SELECT count(*) FROM rules WHERE id=1 AND name='group-1'")==1,"存档经营规则版本不受支持。");
    require(scalar(d,"SELECT count(*) FROM pragma_table_info('contracts') WHERE name='signer'")==1 &&
            scalar(d,"SELECT count(*) FROM pragma_table_info('contract_archive') WHERE name='signer'")==1,
            "这个开发期数据库没有保存签约法人，无法可靠还原，请保留原文件。");
}
string sourceBasename(DB& src) {
    const char* resolved=sqlite3_db_filename(src.h,"main");
    require(resolved && *resolved,"无法识别分支的源存档名。");
    string path=resolved;
    auto split=path.find_last_of("/\\");
    return split==string::npos ? path : path.substr(split+1);
}
void validateOrigin(const groupstore::BranchOrigin& o) {
    require(!o.sourceName.empty() && o.sourceName!="." && o.sourceName!=".." &&
            o.sourceName.find_first_of("/\\")==string::npos &&
            o.week>=1 && o.week<=sim::maxWeek && o.revision>=0 &&
            o.revision<=9000000000000000000LL,"分支来源记录无效。");
}
groupstore::BranchOrigin readOrigin(DB& db) {
    groupstore::BranchOrigin o;
    // Version 2 saves and fresh games can have no lineage table.
    if(!scalar(db,"SELECT EXISTS(SELECT 1 FROM sqlite_schema WHERE type='table' AND name='branch_origin')"))
        return o;
    Stmt row(db,"SELECT id,source_name,week,revision FROM branch_origin");
    if(!row.next()) return o;
    require(row.number(0)==1,"分支来源键无效。");
    In input{row,1}; input(o.sourceName,o.week,o.revision);
    require(!row.next(),"分支来源记录重复。");
    validateOrigin(o); o.known=true; return o;
}
string insertSQL(const string& table,int fields) {
    string sql="INSERT INTO "+table+" VALUES(?"; for(int i=0;i<fields;++i) sql+=",?"; return sql+")";
}
template<class V,class F> void readRows(DB& d,const char* name,V& dest,F fields,int cap,long long base=0) {
    require(base>=0 && base<=9000000000000000LL,"历史记录偏移无效。");
    Stmt q(d,string("SELECT * FROM ")+name+" WHERE n>=? ORDER BY n");
    q.bind(1,base);
    while(q.next()) {
        require(dest.size()<static_cast<std::size_t>(cap) && q.number(0)==base+static_cast<long long>(dest.size()),"存档行数或记录顺序无效。");
        typename V::value_type row{}; In in{q,1}; fields(in,row); dest.push_back(std::move(row));
    }
    // n is the integer primary key. A contiguous tail plus this total also
    // checks the archived prefix, including gaps well before the window.
    const auto count=scalar(d,(string("SELECT count(*) FROM ")+name).c_str());
    require(count==base+static_cast<long long>(dest.size()) &&
            (!count || scalar(d,(string("SELECT min(n) FROM ")+name).c_str())==0),
            "存档记录缺失或历史编号不连续。");
}
void validateSnapshot(const group::State& s) {
    require(group::valid(s),"存档经营状态无效。");
    require(s.reportBase+static_cast<long long>(s.reports.size())==s.week-s.historyStart &&
            (!s.reports.empty() || s.reportBase==0),
            "存档缺少已结算周的周报。");
    // A legacy import can have completed orders before its first native report.
    int collected=0;
    for(const auto& report:s.reports) collected+=report.collected;
    require(collected<=s.completed,"已收尾款总单数少于周报记录。");
    group::Money receipts=0;
    for(const auto& contract:s.lastClosed) receipts+=contract.total-contract.advance;
    require(s.reports.empty() ? s.lastClosed.empty() :
            (s.reports.back().collected==static_cast<int>(s.lastClosed.size()) &&
             s.reports.back().receipts==receipts),
            "最近一周的回款与已结合同不符。");
}
void read(DB& d,group::State& s) {
    identify(d);
    {
        Stmt q(d,"PRAGMA quick_check(1)"); require(q.next(),"SQLite 数据库自检未完成。");
        In input{q,0}; string status; input(status); require(status=="ok","SQLite 数据库结构或索引损坏。");
        Stmt fk(d,"PRAGMA foreign_key_check"); require(!fk.next(),"数据库包含缺失的业务引用。");
    }
    Stmt q(d,"SELECT * FROM meta"); require(q.next() && q.number(0)==0,"存档缺少集团快照。");
    In in{q,1}; Meta{}(in,s); require(!q.next(),"集团快照重复。");
    readRows(d,"companies",s.companies,CompanyRow{hasCompanyNames(d)},64);
    readRows(d,"holdings",s.holdings,HoldingRow{},63);
    readRows(d,"contracts",s.contracts,ContractRow{},1024);
    readRows(d,"payables",s.payables,PayableRow{},1024);
    {
        Stmt find(d,"SELECT * FROM contract_archive WHERE id=?");
        for(auto& c:s.contracts) {
            find.bind(1,c.id); require(find.next(),"待收合同缺少签约归档。");
            Compare cmp{{find,1}}; ContractRow{}(cmp,c); find.reset();
        }
        Stmt bill(d,"SELECT * FROM payable_archive WHERE id=?");
        for(auto& p:s.payables) {
            bill.bind(1,p.id); require(bill.next(),"待付账单缺少采购归档。");
            Compare cmp{{bill,1}}; PayableRow{}(cmp,p); bill.reset();
        }
    }
    {
        Stmt rows(d,"SELECT c.n,a.* FROM last_closed AS c JOIN contract_archive AS a ON a.id=c.id ORDER BY c.n");
        while(rows.next()) {
            require(s.lastClosed.size()<1024 && rows.number(0)==static_cast<long long>(s.lastClosed.size()),"已结合同引用无效。");
            group::Contract c; In input{rows,2}; ContractRow{}(input,c); s.lastClosed.push_back(c);
        }
        require(static_cast<long long>(s.lastClosed.size())==scalar(d,"SELECT count(*) FROM last_closed"),"已结合同缺失。");
    }
    readRows(d,"ledger",s.ledger,LedgerRow{},4096,s.ledgerBase);
    readRows(d,"audit",s.audit,AuditRow{},2048,s.auditBase);
    readRows(d,"reports",s.reports,ReportRow{},104,s.reportBase);
    validateSnapshot(s);
}
template<class V,class F> void writeRows(DB& d,const char* name,const V& rows,F fields,int columns,bool history=false,long long base=0) {
    require(rows.size()<=maxRows,"存档记录超出本版本数目上限。");
    std::size_t start=0;
    if(history) {
        require(base>=0 && base<=9000000000000000LL,"历史记录偏移无效。");
        if(base) {
            Stmt prev(d,string("SELECT n FROM ")+name+" WHERE n=?");
            prev.bind(1,base-1); require(prev.next(),"历史窗口与已有记录不连续。");
        }
        Stmt q(d,string("SELECT * FROM ")+name+" WHERE n>=? ORDER BY n");
        q.bind(1,base);
        while(q.next()) {
            require(start<rows.size() && q.number(0)==base+static_cast<long long>(start),"不能截断已经提交的历史。");
            Compare compare{{q,1}}; fields(compare,rows[start++]);
        }
    }
    Stmt insert(d,insertSQL(name,columns));
    for(std::size_t i=start;i<rows.size();++i) {
        Out out{insert,0}; out(base+static_cast<long long>(i)); fields(out,rows[i]); insert.done(); insert.reset();
    }
}
void write(DB& d,const group::State& s) {
    validateSnapshot(s);
    d.sql("DELETE FROM meta; DELETE FROM holdings; DELETE FROM payables; DELETE FROM contracts; DELETE FROM last_closed; DELETE FROM companies;");
    Stmt q(d,insertSQL("meta",15)); Out out{q,0}; out(0); Meta{}(out,s); q.done();
    writeRows(d,"companies",s.companies,CompanyRow{true},22);
    writeRows(d,"holdings",s.holdings,HoldingRow{},2);
    writeRows(d,"contracts",s.contracts,ContractRow{},19);
    writeRows(d,"payables",s.payables,PayableRow{},6);
    {
        Stmt find(d,"SELECT * FROM payable_archive WHERE id=?");
        Stmt insert(d,insertSQL("payable_archive",6));
        for(auto& bill:s.payables) {
            find.bind(1,bill.id);
            if(find.next()) { Compare cmp{{find,1}}; PayableRow{}(cmp,bill); }
            else { Out row{insert,0}; row(bill.id); PayableRow{}(row,bill); insert.done(); insert.reset(); }
            find.reset();
        }
    }
    {
        Stmt find(d,"SELECT * FROM contract_archive WHERE id=?");
        Stmt insert(d,insertSQL("contract_archive",19));
        auto archive=[&](const group::Contract& c) {
            find.bind(1,c.id);
            if(find.next()) {
                group::Contract prev; In in{find,1}; ContractRow{}(in,prev);
                // Once signed, only the delivery status may advance.
                require(!prev.delivered || c.delivered,"已交付合同不能撤销交付。");
                auto signedTerms=c; signedTerms.delivered=prev.delivered;
                Compare cmp{{find,1}}; ContractRow{}(cmp,signedTerms);
            } else {
                Out row{insert,0}; row(c.id); ContractRow{}(row,c); insert.done(); insert.reset();
            }
            find.reset();
        };
        for(auto& c:s.contracts) archive(c);
        Stmt links(d,"INSERT INTO last_closed VALUES(?,?)");
        for(std::size_t i=0;i<s.lastClosed.size();++i) {
            auto& c=s.lastClosed[i]; archive(c);
            links.bind(1,static_cast<long long>(i)); links.bind(2,c.id); links.done(); links.reset();
        }
        // Newly completed or delivered orders retain their terms and source in the archive.
        d.sql("UPDATE contract_archive SET delivered=1 WHERE delivered=0 AND NOT EXISTS "
              "(SELECT 1 FROM contracts WHERE contracts.id=contract_archive.id AND contracts.delivered=0);");
    }
    writeRows(d,"ledger",s.ledger,LedgerRow{},7,true,s.ledgerBase);
    writeRows(d,"audit",s.audit,AuditRow{},10,true,s.auditBase);
    writeRows(d,"reports",s.reports,ReportRow{},8,true,s.reportBase);
}
std::atomic<unsigned> seq{0};
#ifdef _WIN32
std::wstring widePath(const string& p) {
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p.c_str(),-1,nullptr,0);
    require(n>0,"存档路径不是有效的 UTF-8。"); std::wstring w(n,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p.c_str(),-1,&w[0],n); w.pop_back(); return w;
}
#endif
// Stale journals must never be replayed against a newly published database.
void requireNoSidecars(const string& path) {
    for(const char* suffix:{"-journal","-wal","-shm"}) {
        const auto file=path+suffix;
#ifdef _WIN32
        const auto attrs=GetFileAttributesW(widePath(file).c_str());
        const bool absent=attrs==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND;
#else
        struct stat info{};
        const bool absent=lstat(file.c_str(),&info)!=0 && errno==ENOENT;
#endif
        require(absent,"存档旁存在日志文件或无法检查。请关闭所有客户端并保留完整备份。");
    }
}
struct Temp {
    string name;
    explicit Temp(const string& dst) {
        pathOK(dst);
        for (int attempt=0;attempt<64;++attempt) {
#ifdef _WIN32
            name=dst+".creating."+std::to_string(GetCurrentProcessId())+"."+std::to_string(seq.fetch_add(1));
            HANDLE h=CreateFileW(widePath(name).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
            if(h!=INVALID_HANDLE_VALUE) { CloseHandle(h); return; }
            if(GetLastError()!=ERROR_FILE_EXISTS) break;
#else
            name=dst+".creating."+std::to_string(getpid())+"."+std::to_string(seq.fetch_add(1));
            int fd=open(name.c_str(),O_CREAT|O_EXCL|O_WRONLY,0600);
            if(fd>=0) { close(fd); return; }
            if(errno!=EEXIST) break;
#endif
        }
        throw Error("无法创建临时存档，请检查目录权限和磁盘空间。");
    }
    ~Temp() {
        if(name.empty()) return;
#ifdef _WIN32
        DeleteFileW(widePath(name).c_str());
#else
        unlink(name.c_str());
#endif
    }
    void publish(const string& dst) {
        requireNoSidecars(dst);
        requireNoSidecars(name);
#ifdef _WIN32
        require(MoveFileExW(widePath(name).c_str(),widePath(dst).c_str(),MOVEFILE_WRITE_THROUGH)!=0,
                "目标存档已存在或无法写入。");
        name.clear();
#else
        require(link(name.c_str(),dst.c_str())==0,"目标存档已存在或无法写入。");
#endif
    }
};
template<class F> bool result(string& err,F fn) {
    err.clear(); try { fn(); return true; } catch(const std::exception& e) { err=e.what(); return false; }
}
void createNew(const string& path,const group::State& s) {
    Temp temp(path);
    requireNoSidecars(temp.name);
    {
        DB d(temp.name,true); Tx tx(d,true); d.sql(schema); write(d,s); tx.commit();
        group::State verified; read(d,verified);
    }
    temp.publish(path);
}
template<class V,class F> bool getPage(const string& path,const char* sql,long long from,std::size_t limit,V& page,string& err,F fields) {
    return result(err,[&] {
        require(from>=0 && limit>=1 && limit<=1000,"分页请求无效，每页允许 1 至 1000 条。");
        DB d(path,false); Tx tx(d,false); identify(d); Stmt q(d,sql);
        q.bind(1,from); q.bind(2,static_cast<long long>(limit)); V next;
        while(q.next()) {
            typename V::value_type row{}; In in{q,1}; fields(in,row);
            require(group::validRecord(row),"历史记录的日期、编号或金额无效。");
            next.push_back(std::move(row));
        }
        tx.commit(); page=std::move(next);
    });
}
}

namespace groupstore {
bool branchOrigin(const string& path,BranchOrigin& out,string& err) {
    return result(err,[&] {
        DB d(path,false); Tx tx(d,false); identify(d);
        auto origin=readOrigin(d);
        tx.commit(); out=std::move(origin);
    });
}
bool create(const string& path,const group::State& s,string& err) {
    return result(err,[&] { createNew(path,s); });
}
bool save(const string& path,const group::State& s,long long expected,string& err,const group::State* original) {
    return result(err,[&] {
        require(expected>=0 && expected<LLONG_MAX && s.revision==expected+1,"候选状态版本无效。");
        DB d(path,true); Tx tx(d,true); identify(d);
        Stmt previous(d,"SELECT revision,week,history_start,next_company,next_contract,next_payable,"
                        "ledger_base,audit_base,report_base FROM meta WHERE n=0");
        require(previous.next() && previous.number(0)==expected,"存档已由其他会话更新，请重新加载。");
        require(s.week>=previous.number(1) && s.historyStart==previous.number(2) &&
            s.nextCompany>=previous.number(3) && s.nextContract>=previous.number(4) &&
            s.nextPayable>=previous.number(5) && s.ledgerBase>=previous.number(6) &&
            s.auditBase>=previous.number(7) && s.reportBase>=previous.number(8),
            "经营周数、档案编号或历史偏移不能回退。");
        require(!previous.next(),"集团存档状态重复。");
        if(original) verifyOriginal(d,*original);
        if (!hasCompanyNames(d)) {
            d.sql("ALTER TABLE companies ADD COLUMN name TEXT NOT NULL DEFAULT ''");
        }
        write(d,s); tx.commit();
    });
}
bool load(const string& path,group::State& state,string& err) {
    return result(err,[&] {
        DB d(path,false); Tx tx(d,false); group::State next;
        read(d,next); tx.commit(); state=std::move(next);
    });
}
static bool copySnapshot(const string& source,const string& dest,string& err,long long expected,
                         bool branch,const group::State* original) {
    return result(err,[&] {
        pathOK(source);
        if(!branch) requireNoSidecars(source);
        Temp temp(dest);
        requireNoSidecars(temp.name);
        {
            DB src(source,false), dst(temp.name,true);
            Tx tx(src,false); group::State snap; read(src,snap);
            require(expected<0 || snap.revision==expected,"源存档版本已变化，请重新加载。");
            if(original) verifyOriginal(src,*original);
            const auto parent=branch ? BranchOrigin{true,sourceBasename(src),snap.week,snap.revision} : readOrigin(src);
            sqlite3_backup* bk=sqlite3_backup_init(dst.h,"main",src.h,"main");
            if(!bk) throw Error(sqlite3_errmsg(dst.h));
            int step=sqlite3_backup_step(bk,-1); int done=sqlite3_backup_finish(bk);
            require(step==SQLITE_DONE && done==SQLITE_OK,"无法复制完整 SQLite 快照。");
            tx.commit();
            if(branch) {
                validateOrigin(parent);
                // Replace only the private copy's immediate parent. The source was opened read-only.
                Tx marker(dst,true);
                dst.sql("CREATE TABLE IF NOT EXISTS branch_origin(id INTEGER PRIMARY KEY CHECK(id=1),"
                        "source_name TEXT NOT NULL,week INTEGER NOT NULL,revision INTEGER NOT NULL) STRICT;"
                        "DELETE FROM branch_origin;");
                Stmt q(dst,"INSERT INTO branch_origin VALUES(1,?,?,?)");
                Out output{q,0}; output(parent.sourceName,parent.week,parent.revision); q.done();
                marker.commit();
            }
            group::State verify; read(dst,verify);
            const auto origin=readOrigin(dst);
            require(verify.revision==snap.revision && verify.week==snap.week &&
                    origin.known==parent.known && origin.sourceName==parent.sourceName &&
                    origin.week==parent.week && origin.revision==parent.revision,"分支校验失败。");
        }
        temp.publish(dest);
    });
}
bool fork(const string& source,const string& dest,string& err,long long expected,const group::State* original) {
    return copySnapshot(source,dest,err,expected,true,original);
}
bool importSnapshot(const string& source,const string& dest,string& err) {
    return copySnapshot(source,dest,err,-1,false,nullptr);
}
bool importLegacy(const string& oldPath,const string& newPath,string& err) {
    return result(err,[&] {
        sim::State old; string problem;
        if(!storage::load(old,oldPath,problem)) throw Error(problem);
        group::State s=group::start(old.home);
        s.week=s.historyStart=old.week; s.mode=old.mode; s.market=old.market;
        s.ended=old.ended; s.won=old.won; s.completed=old.completed; s.revision=0; s.weekOpening=old.cash;
        s.ledger.clear(); s.audit.clear(); s.reports.clear(); s.contracts.clear();
        auto& root=s.companies.at(0); root.cash=old.cash; root.debt=old.debt; root.ordered=old.ordered;
        root.stock=0; // v1 has no inventory history.
        for(const auto& b:old.businesses) {
            if(b.sector==old.home) { s.companies[0].capacity=b.level+1; continue; }
            group::Company c; c.id=s.nextCompany++; c.sector=b.sector; c.capacity=b.level+1;
            s.companies.push_back(c); s.holdings.push_back({c.id,b.stake});
        }
        for(const auto& r:old.receipts) {
            group::Contract c; c.id=s.nextContract++; c.unit=0; c.signer=0; c.due=r.due;
            c.total=r.amount; c.legacy=true; c.delivered=true; s.contracts.push_back(c);
        }
        createNew(newPath,s);
    });
}
bool reports(const string& path,int week,std::size_t limit,std::vector<group::Report>& page,string& err) {
    if(week<1) { err="起始周须从 1 开始。"; return false; }
    return getPage(path,"SELECT * FROM reports WHERE week>=? ORDER BY week LIMIT ?",week,limit,page,err,ReportRow{});
}
bool ledgerPage(const string& path,long long offset,std::size_t limit,std::vector<group::Ledger>& page,string& err) {
    return getPage(path,"SELECT * FROM ledger WHERE n>=? ORDER BY n LIMIT ?",offset,limit,page,err,LedgerRow{});
}
bool auditPage(const string& path,long long offset,std::size_t limit,std::vector<group::Audit>& page,string& err) {
    return getPage(path,"SELECT * FROM audit WHERE n>=? ORDER BY n LIMIT ?",offset,limit,page,err,AuditRow{});
}
bool contract(const string& path,int id,group::Contract& out,string& err) {
    return result(err,[&] {
        DB d(path,false); Tx tx(d,false); identify(d);
        Stmt row(d,"SELECT * FROM contract_archive WHERE id=?"); row.bind(1,id);
        require(row.next(),"合同编号不存在。"); group::Contract c; In in{row,1};
        ContractRow{}(in,c); require(c.id==id && group::validRecord(c),"合同记录有误。");
        tx.commit(); out=std::move(c);
    });
}
bool payable(const string& path,int id,group::Payable& out,bool& outstanding,string& err) {
    return result(err,[&] {
        DB d(path,false); Tx tx(d,false); identify(d);
        Stmt row(d,"SELECT a.*,EXISTS(SELECT 1 FROM payables p WHERE p.id=a.id) FROM payable_archive a WHERE a.id=?");
        row.bind(1,id); require(row.next(),"供应商账单编号不存在。");
        In in{row,1}; group::Payable p; bool unpaid=false; PayableRow{}(in,p); in(unpaid);
        require(p.id==id && group::validRecord(p),"供应商账单记录有误。");
        tx.commit(); out=p; outstanding=unpaid;
    });
}
} // namespace groupstore
