// Scriptable reference client for the native front end. All economic decisions go through Session.
#include "group_session.hpp"
#include "world/client.hpp"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace {
using std::string;
bool readCommand(string& line) {
#ifdef _WIN32
    HANDLE input=GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode=0;
    if(GetConsoleMode(input,&mode)) {
        std::wstring wide;
        wchar_t part[256];
        DWORD count=0;
        do {
            if(!ReadConsoleW(input,part,256,&count,nullptr) || !count) return false;
            wide.append(part,count);
        } while(wide.back()!=L'\n');
        while(!wide.empty() && (wide.back()==L'\r' || wide.back()==L'\n')) wide.pop_back();
        int n=WideCharToMultiByte(CP_UTF8,0,wide.data(),static_cast<int>(wide.size()),nullptr,0,nullptr,nullptr);
        line.resize(static_cast<size_t>(n));
        if(n) WideCharToMultiByte(CP_UTF8,0,wide.data(),static_cast<int>(wide.size()),&line[0],n,nullptr,nullptr);
        return true;
    }
#endif
    return static_cast<bool>(std::getline(std::cin,line));
}
void say(const string& s) {
#ifdef _WIN32
    DWORD mode = 0, written = 0;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!s.empty() && GetConsoleMode(h,&mode)) {
        int n=MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),nullptr,0);
        std::wstring wide(n,L' ');
        if (n && MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),&wide[0],n) &&
            WriteConsoleW(h,wide.data(),n,&written,nullptr)) return;
    }
#endif
    std::cout<<s<<std::flush;
}
string num(long long n) { return std::to_string(n); }
bool slotOK(const string& s) {
    return !s.empty() && s.size()<=40 && s.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_")==string::npos;
}
string file(const string& slot) { return "group-"+slot+".sqlite3"; }
const char* orgName(group::Org o) { return o==group::Org::Pool?"资金池":o==group::Org::Division?"并入总部":"独立"; }
const char* resource(group::Resource r) { return r==group::Resource::Stock?"备货单位":r==group::Resource::Equipment?"设备工段":"工时单位"; }
void sectors() {
    for (const auto& s:sim::sectors()) {
        auto q=sim::firstWeekQuote(s.id);
        say(s.id+"  "+s.name+"  首单垫资 "+num(q.outlay)+"  W"+num(q.dueWeek)+" 回款，固定费用 "+num(q.overhead)+"\n");
    }
}
void desk(const play::Session& session,int unit) {
    const auto& s=session.query();
    auto d=session.query(unit);
    if (!d.found) return;
    const auto* business=group::find(s,unit);
    say("\n第 "+num(d.week)+" 周 | #"+num(unit)+" "+(business->name.empty()?"":business->name+" · ")+sim::industryProfile(business->sector).name+
        " | "+(s.mode==sim::Mode::Challenge?"26 周挑战":s.mode==sim::Mode::Sandbox?"普通沙盒":"开发沙盒")+"\n");
    say("账面现金 "+num(d.cash)+"  可调用钱包 "+num(d.wallet)+"  承诺应付 "+num(d.committed)+
        "  留足应付及预算后的余额 "+num(d.spendable)+"  集团现金 "+num(d.groupCash)+
        "  未收合同款 "+num(d.receivable)+"  本周到期 "+num(d.dueThisWeek)+"\n");
    auto offer=[&](const char* name,const group::Quote& q){
        say(string(name)+"  垫资 "+num(q.cost)+"，预收 "+num(q.advance)+"，合同额 "+num(q.gross)+
            "，W"+num(q.deliverWeek)+" 交付，W"+num(q.due)+" 收尾款，"+resource(q.resource)+
            " "+num(q.needed)+"/"+num(q.available)+(q.accepted?"":"  "+q.reason)+"\n");
    };
    if (!s.ended) {offer("普通单",d.standard); offer("加急单",d.rush);}
    if (d.thisWeek.available) say("按当前安排，预计集团期末现金 "+num(d.thisWeek.report.close)+" 元。\n");
    for (const auto& p:d.proposals) say(string(p.needsApproval?"经理待批 ":"经理提议 ")+p.command.verb+" "+p.command.arg+"："+p.reason+"；备选 "+p.alternative+"\n");
    if (s.mode==sim::Mode::Challenge) {
        const auto& p=d.challenge;
        say("挑战进度：W"+num(p.deadline)+" 现金 "+num(p.cash)+" / "+num(p.requiredCash)+
            "，未偿贷款 "+num(p.debt)+"，已回款 "+num(p.completed)+" / "+num(p.requiredOrders)+
            " 单，待付供应商款 "+num(p.unpaidSuppliers)+"。\n");
        if(p.distressedUnit) say("业务 #"+num(p.distressedUnit)+" 所用钱包已无法付清账款。\n");
    }
    if (s.ended) say(s.won?"已通关，可先 fork 复制存档，再选择 sandbox 或 developer。\n":"本次挑战已结束。\n");
}
void help() {
    say("只读：desk 办公桌 / companies 公司 / unit 编号 切换 / books 合同与流水 / log 经理日志 / reports 周报 / sectors 行业\n"
        "名称：rename 公司名，rename 不带名称可恢复默认。\n"
        "签单：order standard 或 order rush，后可附 数量 报价百分比 预收百分比 交期周数 [供给业务编号]\n"
        "配置：resource 数量 现款采购 / credit-resource 数量 赊购 / upgrade 数量 扩建 / budget 金额 周预算（-1 不限）\n"
        "经营：borrow 金额 / repay 金额 / expand 行业 / invest 行业 / acquire 行业 / fund 金额 从总部拨入当前公司\n"
        "组织：pool 加入 / leave 退出 / merge 并入 / dividend 派发总额\n"
        "授权：policy 支出上限 现金储备 产能百分比 优先级 需审批(0/1) [订单权限 资源权限 融资权限，各 0/1]\n"
        "经理：approve 批准 / dismiss 驳回 / takeover 接管。变更先预览，用 yes 确认或 cancel 放弃。\n"
        "推进：week 手动结算。存档：fork 新槽（继续留在原档）/ open 槽 / compare 槽 / quit\n"
        "通关：sandbox 或 developer。实验：grant 正负金额 / market low|normal|high。\n");
}
bool command(const string& verb,std::istringstream& in,int company,group::Command& c) {
    c.verb=verb; c.company=company;
    if (verb=="rename") {
        std::getline(in>>std::ws,c.arg);
        return true;
    } else if (verb=="order") {
        if (!(in>>c.arg)) return false;
        in>>std::ws;
        if (!in.eof()) {
            if (!(in>>c.terms.units>>c.terms.price>>c.terms.advance>>c.terms.delivery)) return false;
            in>>std::ws; if (!in.eof() && !(in>>c.resourceUnit)) return false;
        }
    } else if (verb=="expand" || verb=="acquire" || verb=="invest" || verb=="market") {
        if (!(in>>c.arg)) return false;
    } else if (verb=="borrow" || verb=="repay" || verb=="grant" || verb=="fund" || verb=="resource" || verb=="dividend" ||
               verb=="upgrade" || verb=="budget" || verb=="credit-resource") {
        if (!(in>>c.amount)) return false;
    } else if (verb=="policy") {
        int approve=1,orders=1,res=0,finance=0;
        if (!(in>>c.policy.limit>>c.policy.reserve>>c.policy.capacity>>c.policy.priority>>approve)) return false;
        in>>std::ws;
        if (!in.eof() && !(in>>orders>>res>>finance)) return false;
        for (int x:{approve,orders,res,finance}) if (x<0 || x>1) return false;
        c.policy.approval=approve!=0; c.policy.orders=orders!=0;
        c.policy.resources=res!=0; c.policy.finance=finance!=0;
    } else if (verb!="pool" && verb!="leave" && verb!="merge" && verb!="sandbox" && verb!="developer" &&
        verb!="approve" && verb!="dismiss" && verb!="takeover") return false;
    string extra;
    return !(in>>extra);
}
int fixtures(){
    say("[\n"); bool first=true;
    for (const auto& sector:{"retail","manufacturing"}){
        auto s=group::start(sector);
        group::Command c;c.verb="order";c.arg="standard";
        const auto q=group::quote(s,c); const auto opening=group::groupCash(s);
        string error;
        if(!group::apply(s,c,error)) return 1;
        auto signedCash=group::groupCash(s);
        if(!group::settle(s,error)) return 1;
        if(!first)say(",\n");
        first=false;
        say(string("  {\"sector\":\"")+sector+"\",\"opening\":"+num(opening)+",\"outlay\":"+num(q.cost)+
            ",\"contract\":"+num(q.gross)+",\"cashAfterSigning\":"+num(signedCash)+",\"dueWeek\":"+num(q.due)+
            ",\"overhead\":"+num(s.reports.back().expenses)+",\"weekOneClose\":"+num(group::groupCash(s))+"}");
    }
    say("\n]\n");return 0;
}
int run(int argc,char** argv) {
    for(int i=1;i<argc;++i) {
        const string arg=argv[i];
        if(arg=="--world" || arg=="--start-year" || arg=="--city" || arg=="--partner-city" || arg=="--difficulty")
            return world::runCli(argc,argv,readCommand,say);
    }
    play::Session session;
    string slot="main", start, legacy, err;
    if(argc==2 && string(argv[1])=="--fixtures")return fixtures();
    if(argc==2 && string(argv[1])=="--build-info") {
#if defined(__aarch64__) || defined(_M_ARM64)
        const string arch="arm64";
#elif defined(__x86_64__) || defined(_M_X64)
        const string arch="x64";
#elif defined(__i386__) || defined(_M_IX86)
        const string arch="x86";
#else
        const string arch="unknown";
#endif
        say("{\"version\":\"" SIMULATOR_VERSION "\",\"commit\":\"" SIMULATOR_COMMIT
            "\",\"source\":\"" SIMULATOR_CORE_HASH "\",\"platform\":\"" SIMULATOR_PLATFORM
            "\",\"arch\":\""+arch+"\"}\n");
        return 0;
    }
    for(int i=1;i<argc;++i) {
        string key=argv[i];
        if(key=="--help"){say("simulator_group --world --help  新版经营世界\nsimulator_group [--slot NAME] [--start 行业 | --import 旧存档路径]\nsimulator_group --fixtures | --build-info\n");return 0;}
        if(i+1>=argc) return 2;
        if(key=="--slot") slot=argv[++i];
        else if(key=="--start") start=argv[++i];
        else if(key=="--import") legacy=argv[++i];
        else return 2;
    }
    if(!slotOK(slot) || (!start.empty() && !legacy.empty())) return 2;
    if(!legacy.empty()) {
        if(!session.importLegacy(legacy,file(slot),err)){say(err+"\n");return 1;}
    } else if(!start.empty()) {
        if(!session.create(file(slot),start,err)){say(err+"\n");return 1;}
    } else if(std::ifstream(file(slot),std::ios::binary).good()) {
        if(!session.open(file(slot),err)){say(err+"\n");return 1;}
    } else {
        sectors(); say("输入开局行业代号（或 quit）：");
        if(!readCommand(start) || start=="quit") return 0;
        if(!session.create(file(slot),start,err)){say(err+"\n");return 1;}
    }
    int unit=1; string line;
    std::unique_ptr<play::Preview> pending;
    help(); desk(session,unit);
    for(;;) {
        say("\n["+slot+"] > "); if(!readCommand(line)) break;
        std::istringstream in(line); string verb; in>>verb;
        const auto& s=session.query();
        if(verb.empty()) continue;
        if(verb=="week" || verb=="yes" || verb=="cancel") {
            string extra;
            if(in>>extra) { say("该操作不接受额外参数。\n"); continue; }
        }
        if(verb=="quit" || verb=="q") break;
        if(verb=="help" || verb=="?"){ help();continue; }
        if(verb=="desk"){desk(session,unit);continue;}
        if(verb=="sectors"){sectors();continue;}
        if(verb=="companies") {
            for(const auto& c:s.companies) say("#"+num(c.id)+" "+(c.name.empty()?"":c.name+" · ")+c.sector+" "+orgName(c.org)+" 股权 "+num(group::stake(s,c.id))+
                "%，现金 "+num(c.cash)+"，贷款 "+num(c.debt)+"，产能 "+num(c.used)+"/"+num(c.capacity)+"\n");
            continue;
        }
        if(verb=="unit"){int id=0;string extra;if(in>>id && !(in>>extra) && group::find(s,id)){unit=id;pending.reset();desk(session,unit);}else say("未知公司编号。\n");continue;}
        if(verb=="books"){
            for(const auto& r:s.contracts) say("合同 #"+num(r.id)+(r.legacy?" 历史来源未知":" 业务 #"+num(r.unit))+
                " 未收 "+num(r.total-r.advance)+" W"+num(r.due)+" 到期\n");
            for(const auto& e:s.ledger) say("W"+num(e.week)+" #"+num(e.unit)+" "+e.kind+" "+num(e.amount)+"\n");
            for(const auto& b:s.payables) say("应付 #"+num(b.id)+" 业务 #"+num(b.unit)+" W"+num(b.due)+" 支付 "+num(b.amount)+" 元\n");
            continue;
        }
        if(verb=="log"){for(const auto& a:s.audit) say("W"+num(a.week)+" #"+num(a.unit)+" "+a.actor+" "+a.action+
            " "+a.status+" "+a.reason+" 备选 "+a.alternative+" 预计 "+num(a.expected)+"，实际 "+num(a.actual)+"\n");continue;}
        if(verb=="reports"){for(const auto& r:s.reports) say("W"+num(r.week)+" 期初 "+num(r.open)+"，回款 "+num(r.receipts)+
            "，费用 "+num(r.expenses)+"，供应商付款 "+num(r.payablesPaid)+"，利息 "+num(r.interest)+"，期末 "+num(r.close)+"\n");continue;}
        if(verb=="fork" || verb=="open" || verb=="compare"){
            string other,extra; in>>other;
            if(!slotOK(other) || (verb!="compare" && in>>extra)){say("请输入合法槽名。\n");continue;}
            if(verb=="fork"){say(session.forkTo(file(other),err)?"已复制，当前仍在原档。\n":err+"\n");}
            else if(verb=="open"){if(session.open(file(other),err)){slot=other;pending.reset();unit=1;desk(session,unit);}else say(err+"\n");}
            else{play::Session rhs;if(!rhs.open(file(other),err)){say(err+"\n");continue;}
                int first=std::max(1,std::max(s.week,rhs.query().week)-26);
                in>>std::ws;
                if(!in.eof() && (!(in>>first) || first<1 || in>>extra)) { say("请输入有效的对照起始周。\n");continue; }
                group::State left,right;
                if(!session.reports(first,26,left.reports,err)||!rhs.reports(first,26,right.reports,err)){say(err+"\n");continue;}
                for(const auto& row:play::compareWeeks(left,right)) say("W"+num(row.week)+" 期末 "+
                    (row.hasLeft?num(row.left.close):"无记录")+" | "+(row.hasRight?num(row.right.close):"无记录")+
                    "，尾款 "+(row.hasLeft?num(row.left.receipts):"无记录")+" | "+(row.hasRight?num(row.right.receipts):"无记录")+"\n");}
            continue;
        }
        if(verb=="cancel"){pending.reset();say("已取消。\n");continue;}
        if(verb=="yes"){
            if(!pending){say("当前没有待确认方案。\n");continue;}
            if(session.commit(*pending,err)) {
                pending.reset();
                say("已执行并保存。\n");
            } else say(err+" 待确认方案仍保留。\n");
            continue;
        }
        if(verb=="week"){
            if(pending){say("请先 yes 确认或 cancel 放弃当前方案。\n");continue;}
            if(!session.settleWeek(s.revision,err))say(err+"\n");else desk(session,unit);continue;
        }
        pending.reset();group::Command c;
        if(!command(verb,in,unit,c)){say("操作或参数无效。输入 help 查看示例。\n");continue;}
        auto p=session.preview(c);const auto& e=p.effects();
        if(!e.allowed){say("未执行："+e.reason+"\n");continue;}
        say("预览 "+c.verb+" / 业务 #"+num(c.company)+"，集团现金 "+num(e.before)+" → "+num(e.after)+" 元。\n");
        if(c.verb=="rename")say(c.arg.empty()?"  恢复默认名称\n":"  新名称 "+c.arg+"\n");
        for(const auto& d:e.companies) say("  #"+num(d.company)+" 账面 "+num(d.before)+" → "+num(d.after)+"；"+orgName(d.orgAfter)+"\n");
        for(const auto& r:e.signedContracts) say("  W"+num(r.due)+" 收尾款 "+num(r.total-r.advance)+" 元。\n");
        if(e.handover.from) say("  转入总部的贷款 "+num(e.handover.debt)+" 元，未收合同 "+
            num(e.handover.receivableContracts.size())+" 份，未结应付 "+num(e.handover.unpaidBills.size())+
            " 笔。可先 fork 新槽 保留并入前进度。\n");
        if(e.endOfWeek.available)say("  预计期末集团现金 "+num(e.endOfWeek.report.close)+" 元。\n");
        say("输入 yes 执行，或 cancel 取消。\n");pending.reset(new play::Preview(std::move(p)));
    }
    return 0;
}
}
#if defined(_WIN32) && defined(_MSC_VER)
#include "windows_arguments.hpp"
int wmain(int argc,wchar_t** argv) { return runUtf8(argc,argv,run); }
#else
int main(int argc,char** argv) { return run(argc,argv); }
#endif
