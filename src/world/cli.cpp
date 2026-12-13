#include "client.hpp"
#include "engine.hpp"
#include "dbpath.hpp"

#include <sstream>
#include <map>
#include <iomanip>

namespace world {
namespace {
using std::string;
using std::to_string;
using engine::require;
const char* helpText=
    "simulator_group --world [--slot game] [--start retail --start-year 2010 --city 3]\n"
    "  [--mode mainland|local|cross-border] [--partner-city 28] [--seed 7] [--challenge]\n"
    "  [--difficulty standard|realistic]  默认缓冲或拟真经营\n"
    "  --cities [首发|预留|全部|搜索词]   --routes   --name 企业名\n"
    "  --dossier | --timeline | --partners | --rights [--action goods]  --city 地点 [--partner-city 地点]\n"
    "  [--as-of YYYY-MM-DD | --year 年] [--start 路线] [--sources]   --source 资料编号\n"
    "dossier [城市] / timeline [城市] / rights 城市 [行业] / source 编号 / partners\n"
    "wind-down / arrange / relocate 城市 / joint 城市 行业 / divest 合营编号\n"
    "holdings / remit 收益编号 / reinvest 收益编号\n"
    "desk / jobs / suggest / yes / cancel / next / decision / hours N / days N / until YYYY-MM-DD / quit\n"
    "buy 数量 / alternative 数量 / credit 数量 / accept [数量] / start 业务号 / deliver 业务号\n"
    "fix|collect|extend|writeoff|cancel-job 业务号 / transfer 数量 来源网点号\n"
    "price 百分数 / quality|segment|risk 0..2 / channel|shift 0..1 / promote 金额\n"
    "hire / release / train / upgrade 升级或勘探 / mine-line 增加采掘线 / delegate 0..15 / budget 金额 / reserve 金额\n"
    "compare 比较客群 / position 0..2 选择报价方案 / pass 婉拒申请 / insights 经营复盘 / forecast 七日资金日历 / adjust 复核调整建议\n"
    "margin 最低贡献率基点 / risk-limit 逾期概率上限基点 / lots 库存批次 / campaigns 推广明细\n"
    "permit / mandate / license / terms 利率基点 天数 / deposit|withdraw|borrow|repay 金额 / investor 股份百分数\n"
    "partner 城市号 / branch 城市号 行业 / invest|acquire|sell 企业号 / unit 网点号\n"
    "rescue / restructure / liquidate / restart 行业 / rename 名称 / fork 存档名\n"
    "sites / firms [城市号] / market [城市号] / books / ledger / reports / history / digest\n"
    "金额用总部当期币种。每次操作先预览，输入 yes 落账。next 推进一个事件，decision 等待当前业务。\n";
const char* directory="Worlds";
void ensureDirectory() {
#ifdef _WIN32
    auto path=dbpath::widePath(directory);
    if(!CreateDirectoryW(path.c_str(),nullptr))
        require(GetLastError()==ERROR_ALREADY_EXISTS,"无法建立 Worlds 目录");
#else
    if(mkdir(directory,0700)!=0) require(errno==EEXIST,"无法建立 Worlds 目录");
#endif
    require(ordinaryDirectory(directory),"Worlds 需要为普通目录");
}
void end(std::istringstream& in) {string extra;require(!(in>>extra),"参数过多");}
int integer(std::istringstream& in) {
    int n=-1; require(bool(in>>n) && n>=0,"请输入非负整数");return n;
}
int kind(std::istringstream& in) {
    string key; in>>key;int k=findRoute(key);require(k>=0,"行业代号错误");return k;
}
int which(std::istringstream& in) {
    string word;in>>word;int id=findCity(word);require(id>0,"城市不明确，请用编号");return id;
}
Command parse(const World& w,int unit,const string& verb,std::istringstream& in) {
    static const std::map<string,Op> actions={
        {"buy",Op::Buy},{"credit",Op::CreditBuy},{"alternative",Op::Buy},{"accept",Op::Accept},
        {"start",Op::Start},{"deliver",Op::Deliver},{"fix",Op::Fix},{"cancel-job",Op::Cancel},
        {"collect",Op::Collect},{"extend",Op::Extend},{"writeoff",Op::WriteOff},{"price",Op::Price},
        {"quality",Op::Quality},{"segment",Op::Segment},{"channel",Op::Channel},{"shift",Op::Shift},
        {"promote",Op::Promote},{"hire",Op::Hire},{"release",Op::Release},{"train",Op::Train},
        {"upgrade",Op::Equipment},{"mine-line",Op::MineLine},{"delegate",Op::Delegate},{"budget",Op::Budget},{"reserve",Op::Reserve},
        {"position",Op::Position},{"pass",Op::Pass},{"margin",Op::MinimumMargin},{"risk-limit",Op::RiskLimit},
        {"license",Op::Licence},{"mandate",Op::Mandate},{"terms",Op::Terms},{"risk",Op::Risk},{"deposit",Op::Deposit},
        {"withdraw",Op::ReturnDeposit},{"borrow",Op::Loan},{"repay",Op::Repay},{"investor",Op::Investor},
        {"rescue",Op::Rescue},{"restructure",Op::Restructure},{"liquidate",Op::Liquidate},
        {"restart",Op::Restart},{"partner",Op::Partner},{"branch",Op::Branch},{"invest",Op::Invest},
        {"wind-down",Op::Withdraw},{"arrange",Op::Arrange},{"relocate",Op::Relocate},
        {"joint",Op::Joint},{"divest",Op::Divest},{"remit",Op::Remit},{"reinvest",Op::Reinvest},
        {"acquire",Op::Acquire},{"sell",Op::Sell},{"transfer",Op::Transfer},{"rename",Op::Rename}
    };
    if(verb=="adjust") {
        end(in);
        const auto change=adjustment(w,unit);
        require(!change.title.empty(),"暂无可直接调整的停工建议，请用 insights 查看经营情况");
        return change.proposal;
    }
    if(verb=="suggest") {
        end(in);
        require(!pendingDecision(w),decisionMessage(w));
        auto c=recommended(w,unit);
        require(c.op!=Op::Acknowledge,"请用 next 推进时间，或调整经营策略");
        return c;
    }
    auto type=actions.find(verb);require(type!=actions.end(),"输入 help 查看可用操作");
    Command c;c.op=type->second;c.site=unit;
    switch(c.op) {
        case Op::Buy: case Op::CreditBuy: c.value=integer(in);c.option=verb=="alternative";break;
        case Op::Accept: in>>std::ws;if(!in.eof()) c.value=integer(in);break;
        case Op::Start: case Op::Deliver: case Op::Fix: case Op::Cancel: case Op::WriteOff:
        case Op::Collect: case Op::Extend: case Op::Invest: case Op::Acquire: case Op::Sell: case Op::Partner:
        case Op::Divest: case Op::Remit: case Op::Reinvest:
            c.target=integer(in);break;
        case Op::Price: case Op::Quality: case Op::Shift: case Op::Segment: case Op::Risk: case Op::Channel:
        case Op::MinimumMargin: case Op::RiskLimit: case Op::Position:
        case Op::Delegate: case Op::Investor: c.value=integer(in);break;
        case Op::Budget: case Op::Reserve: case Op::Loan: case Op::Repay: case Op::Deposit:
        case Op::ReturnDeposit: case Op::Promote: {
            string a;in>>a;Amount value=0;require(parseAmount(a,value),"金额应为非负数字，至多两位小数");
            c.value=bookUnits(w,value);break;
        }
        case Op::Transfer:c.value=integer(in);c.target=integer(in);break;
        case Op::Relocate:c.target=which(in);break;
        case Op::Joint: case Op::Branch:c.target=which(in);c.option=kind(in);break;
        case Op::Terms:c.value=integer(in);c.option=integer(in);break;
        case Op::Restart:c.option=kind(in); break;
        case Op::Rename:std::getline(in>>std::ws,c.text);break;
        default:break;
    }
    end(in);
    return c;
}
std::string lines(const std::vector<string>& text) {
    string result;
    for(const auto& line:text) result+=line+"\n";
    return result;
}
Tick civilDay(const string& s) {
    std::istringstream in(s);
    int y=0,m=0,d=0;char a=0,b=0;
    require(bool(in>>y>>a>>m>>b>>d) && a=='-' && b=='-' && y>=1920 && y<=2400,
            "查询日期为 1920 至 2400 年内的 YYYY-MM-DD");
    end(in);return at(y,m,d,8);
}
string partners(int from,Tick now,int kind) {
    string text;
    for(int i=1;i<=CityCount;++i) if(i!=from) {
        auto decision=chronicle::trade(from,i,now,kind);
        if(decision.allowed()) text+=to_string(i)+" "+cityName(i,now)+" · "+decision.reason()+"\n";
    }
    return text.empty()?"尚无可核验的对应跨境交易及结算路径。\n":text;
}
string report(const World& w,int unit,const string& verb,std::istringstream& in) {
    std::ostringstream o;
    if(verb=="desk") return summary(w,unit);
    if(verb=="digest") o<<std::hex<<outcomeDigest(w)<<"\n";
    else if(verb=="dossier" || verb=="timeline" || verb=="rights") {
        const auto& u=*site(w,unit);in>>std::ws;
        int id=in.eof()?u.city:which(in);
        in>>std::ws;int k=in.eof()?u.kind:kind(in);
        if(verb=="dossier") o<<lines(businessHistory(w,id,k));
        if(verb=="timeline") o<<lines(chronicle::history(id,w.now,-1,true));
        if(verb=="rights") {
            o<<lines(chronicle::rights(w.spec.city,id,w.now,k));
            if(u.city!=w.spec.city && u.city!=id)
                o<<"当前网点交易　"<<chronicle::trade(u.city,id,w.now,k).reason()<<"\n";
            auto gap=expansionBlock(w,id,k,Op::Branch);
            if(!gap.empty()) o<<"本集团设点限制　"<<gap<<"\n";
        }
    } else if(verb=="source") {
        string code;in>>code;require(chronicle::source(code)!=nullptr,"未收录的资料编号");
        o<<lines(chronicle::citations(code,true));
    } else if(verb=="partners") {
        auto& u=*site(w,unit);o<<partners(u.city,w.now,u.kind);
    } else if(verb=="holdings") {
        int i=0;
        for(const auto& v:w.ventures)
            o<<"合营 #"<<++i<<" "<<cityName(v.city,w.now)<<" "<<route(v.kind).business
             <<(v.ended?" 已退出":" 持有 40%")<<" 账面出资 "<<cash(w,v.cost)<<" 累计分配 "<<cash(w,v.paid)<<"\n";
        i=0;
        for(const auto& e:w.earnings)
            o<<"收益 #"<<++i<<" "<<cityName(e.city,w.now)<<" "<<route(e.kind).business<<" "<<cash(w,e.due)
             <<" "<<chronicle::evaluate(w.spec.city,e.city,w.now,e.kind,chronicle::Action::Remit).reason()<<"\n";
    } else if(verb=="jobs") {
        const auto list=workQueue(w,unit,w.attentionJob);
        o<<"未结清 "<<list.size()<<" 笔\n";
        for(const auto* j:list) o<<describe(w,*j)<<"  "<<status(w,*j)
            <<(j->deadline && engine::beforeDelivery(j->stage)?" · 交付截止 "+stamp(j->deadline):"")<<"\n";
    } else if(verb=="forecast") {
        require(!w.bankrupt,"企业已清算，请先重新创业");
        const auto plan=forecast(w);
        o<<"七日资金日历 · 现金 "<<cash(w,w.book.cash())<<"　已预留 "<<cash(w,plan.reserved)
         <<"　起点 "<<cash(w,plan.opening)<<"　缺口 "<<cash(w,plan.gap)<<"\n";
        for(const auto& d:plan.days)
            o<<stamp(d.until)<<"　预计回款 "<<cash(w,d.receipts)<<"　日常开支 "<<cash(w,d.operations)
             <<"　到期及税费 "<<cash(w,d.obligations)<<"　最低 "<<cash(w,d.lowest)
             <<"　期末 "<<cash(w,d.balance)<<"\n";
        o<<"按每 24 小时统计。已确认回款按九成估入，不含新签和续费。先收后付，日内仍可能短缺。\n";
    } else if(verb=="insights") {
        const auto& u=*site(w,unit);
        o<<"可用资金 "<<cash(w,availableCapital(w))<<"　七日缺口 "<<cash(w,sevenDayGap(w))
         <<"　可供扩张 "<<cash(w,freeForGrowth(w))<<"　主营净利润 "<<cash(w,operatingProfit(w))<<"\n";
        for(int days:{7,30}) {
            const auto r=reviewPeriod(w,days);
            o<<"近 "<<days<<" 日 · 已结账 "<<r.days<<" 天　交付 "<<r.completed<<"　收入 "<<cash(w,r.sales)
             <<"　利润 "<<cash(w,r.profit)<<"　经营现金流 "<<cash(w,r.operating)
             <<"　投资 "<<cash(w,r.investing)<<"　融资 "<<cash(w,r.financing)<<"\n";
            const auto store=reviewOutlet(u,days);
            const auto& v=store.totals;
            o<<"本店 "<<store.days<<" 日　贡献 "<<cash(w,v.sales-v.costs)<<"　回款 "<<cash(w,v.receipts)
             <<"　复购销量 "<<v.returning<<"/"<<v.shipped<<"　推广 "<<cash(w,v.marketing)
             <<"　推广回款估算 "<<cash(w,v.attributed)<<"\n"<<reviewAdvice(w,days)<<"\n";
        }
        o<<operatingTip(u)<<"\n"<<customerReport(w,unit)<<"\n"
         <<"最低贡献率 "<<pct(u.minMargin)<<"　逾期概率上限 "<<pct(u.riskLimit)
         <<"　员工已用 "<<cash(w,u.spent)<<"　待付 "<<cash(w,engine::outstandingCommitments(w,unit))<<"\n";
        for(const auto& task:priorities(w,unit)) o<<task.title<<"　"<<task.detail<<"\n";
    } else if(verb=="compare") {
        for(int i=0;i<3;++i) {
            const auto choice=compareOffer(w,unit,i);
            const auto& q=choice.quote;
            o<<i<<"　"<<choice.terms;
            if(q.reason.empty()) o<<"　需求 "<<q.available<<q.unit<<"　贡献 "<<cash(w,q.contribution)
                <<"　垫付 "<<cash(w,q.upfront)<<"　周转预留 "<<cash(w,q.bridge)<<"　预计到账 "<<stamp(q.receipt)
                <<(q.lapseBps?"　退保 "+pct(q.lapseBps):"　逾期 "+pct(q.defaultBps));
            else o<<"　"<<q.reason;
            o<<"\n";
        }
    } else if(verb=="lots") {
        o<<"进货时间　品质　数量　账面成本\n";
        for(const auto& b:site(w,unit)->lots)
            o<<stamp(b.received)<<"　"<<gradeName(b.grade)<<"　"<<b.units<<"　"<<cash(w,b.cost)<<"\n";
    } else if(verb=="campaigns") {
        auto& u=*site(w,unit);o<<customerReport(w,unit)<<"\n";
        for(const auto& c:u.campaigns)
            o<<audienceName(u.kind,c.segment)<<"　投入 "<<cash(w,c.cost)<<"　截止 "<<stamp(c.end)<<"\n";
    } else if(verb=="permit") {
        const auto p=permit(w,unit);
        o<<"资产 "<<cash(w,p.capital)<<" 费用 "<<cash(w,p.cost)<<" 人手 "<<p.staff
         <<" 技能 "<<p.skill<<" 信用 "<<p.credit<<" 交付 "<<p.completed<<" "<<p.gap
         <<"\n合作业务 "<<(p.mandateGap.empty()?"可申请":p.mandateGap)<<"\n";
    } else if(verb=="books") {
        for(int i=0;i<AccountCount;++i) o<<accountName(i)<<" "<<cash(w,w.book.get(i))<<"\n";
        o<<"资产 "<<cash(w,w.book.assets())<<" 负债 "<<cash(w,w.book.liabilities())<<" 净资产 "<<cash(w,w.book.equity())<<"\n";
    } else if(verb=="reports") {
        for(const auto& d:w.days) o<<stamp(d.time)<<" 收入 "<<cash(w,d.sales)<<" 利润 "<<cash(w,d.profit)
            <<" 现金变化 "<<cash(w,d.change)<<" 期末 "<<cash(w,d.cash)<<"\n";
    } else if(verb=="ledger") {
        for(const auto& a:w.ledger) o<<stamp(a.time)<<" #"<<a.job<<" "<<a.memo<<" 借 "<<accountName(a.debit)
           <<" 贷 "<<accountName(a.credit)<<" "<<cash(w,a.value)<<"\n";
    } else if(verb=="history") {
        for(const auto& e:w.events) o<<stamp(e.time)<<" "<<e.note<<"\n";
        for(const auto& e:w.branches) o<<stamp(e.time)<<" 重要记录 "<<e.note<<"\n";
    } else if(verb=="sites") {
        for(const auto& u:w.sites) o<<"#"<<u.id<<" "<<cityName(u.city,w.now)<<" "<<route(u.kind).business
            <<" "<<standingName(u.standing)<<" 员工 "<<u.staff<<" 销售 "<<cash(w,u.sales)<<" 成本 "<<cash(w,u.outlay)<<"\n";
    } else if(verb=="market" || verb=="firms") {
        const auto& u=*site(w,unit);
        in>>std::ws;
        int id=in.eof()?u.city:which(in);
        const auto m=market(id,w.now,u.kind,pathAt(w,id));
        o<<cityName(id,w.now)<<" "<<marketName(id,w.now)<<" "<<currencyName(id,w.now)
          <<" 结算汇率 "<<number(m.econ.spot,6)<<" / USD  贷款 "<<pct(m.econ.lending)
          <<" 政策 "<<pct(m.econ.policy)<<" 增长 "<<pct(m.econ.growth)<<" 通胀 "<<pct(m.econ.inflation)
          <<"\n"<<provenance(m.econ)<<"\n"<<eligibility(id,w.now,u.kind,w.path)<<"\n";
        if(verb=="firms") for(const auto& f:w.firms) if(f.city==id && f.generation) o<<firmName(f)
          <<"  员工 "<<f.employees<<" 库存 "<<f.lots<<" 现金 "<<cash(w,f.book.cash())<<" 负债 "
          <<cash(w,f.book.liabilities())<<" 持股 "<<f.equityShare<<"%\n";
    } else return {};
    end(in);return o.str().empty()?"暂无记录\n":o.str();
}
}
int runCli(int argc,char** argv,bool (*read)(string&),void (*write)(const string&)) {
    try {
        Options opts;string error,query,filter,sourceCode,action;
        Tick asOf=0;bool bibliography=false;
        for(int i=1;i<argc;++i) {
            string key=argv[i];
            if(key=="--world") continue;
            if(key=="--help") {write(helpText);return 0;}
            if(key=="--routes") {
                for(int k=0;k<RouteCount;++k) write(string(route(k).key)+"  "+route(k).business+"\n");
                return 0;
            }
            if(key=="--cities" || key=="--dossier" || key=="--timeline" ||
               key=="--rights" || key=="--partners") {
                require(query.empty(),"每次请选择一种历史查询");
                query=key;
                if(key=="--cities" && i+1<argc && string(argv[i+1]).find("--")!=0) filter=argv[++i];
                continue;
            }
            if(key=="--sources") {bibliography=true;continue;}
            if(key=="--as-of" || key=="--action" || key=="--source") {
                require(i+1<argc,"缺少参数 "+key);
                if(key=="--as-of") asOf=civilDay(argv[++i]);
                else if(key=="--action") action=argv[++i];
                else sourceCode=argv[++i];
                continue;
            }
            if(key=="--challenge") {opts.spec.challenge=true;opts.newWorld=true;continue;}
            require(i+1<argc,"选项需要参数 "+key);
            if(!parseSetting(opts,key,argv[++i],error)) throw std::invalid_argument(error);
        }
        if(!sourceCode.empty()) {
            require(chronicle::source(sourceCode)!=nullptr,"未收录的资料编号");
            write(lines(chronicle::citations(sourceCode,true)));
            return 0;
        }
        if(!query.empty()) {
            const auto& s=opts.spec;
            require(asOf || (s.year>=1920 && s.year<=2400),"查询年份超出范围");
            const Tick t=asOf?asOf:at(s.year,1,1,8);
            const int id=s.city,k=s.kind,target=s.partner?s.partner:id;
            if(query=="--cities") {
                for(int n:search(filter.empty()?"首发":filter)) {
                    auto d=chronicle::evaluate(n,n,t,k,chronicle::Action::Local);
                    write(to_string(n)+"  "+marketName(n,t)+"  "+cityName(n,t)+"  "+city(n).english+
                          "  "+chronicle::statusName(d.status)+" · "+d.form+"\n");
                }
            } else if(query=="--dossier") {
                write(lines(chronicle::dossier(id,t,k,bibliography)));
                string allowed;
                for(int r=0;r<RouteCount;++r) if(eligibility(id,t,r).empty()) allowed+=" "+string(route(r).key);
                if(chronicle::reserved(id)) write("本期保留档案，暂不开放经营。\n");
                else write(allowed.empty()?"该地此时无可核实的独立创业选项。\n":"可申请路线"+allowed+"\n");
            } else if(query=="--timeline") write(lines(chronicle::history(id,t,-1,true)));
            else if(query=="--partners") {
                const auto blocked=eligibility(id,t,k);
                write(blocked.empty()?partners(id,t,k):blocked+"\n");
            } else if(action.empty()) write(lines(chronicle::rights(id,target,t,k)));
            else {
                const auto op=chronicle::actionKey(action);
                require(op!=chronicle::Action::Count,"未收录的准入动作");
                const auto d=chronicle::evaluate(id,target,t,k,op);
                write(string(chronicle::actionName(op))+"　"+d.reason()+"\n");
                if(bibliography) write(lines(chronicle::citations(d.sources,true)));
            }
            return 0;
        }
        require(!asOf && action.empty() && !bibliography,"历史查询参数须配合 --dossier、--timeline 或 --rights");
        ensureDirectory();
        auto path=storagePath(directory,opts.slot);
        Session s;
        const bool ok=opts.newWorld ? s.create(opts.spec,path,error):s.open(path,error);
        if(!ok) {write(error+"\n");return 1;}
        int unit=s.query().primary; Preview pending;string line;
        if(s.activePath()!=path) write("已建立第 "+to_string(DataVersion)+" 版副本，原存档保持不变。\n");
        write("MimiEnterprise · "+s.activePath()+"   help 查看操作\n"+summary(s.query(),unit));
        while(read(line)) {
            std::istringstream in(line);string verb;in>>verb;
            if(verb.empty()) continue;
            if(verb=="quit" || verb=="q") break;
            if(verb=="help") {write(helpText);continue;}
            try {
                const auto& w=s.query();
                if(verb=="cancel") {pending=Preview{};write("已取消\n");continue;}
                if(verb=="yes") {
                    require(pending.allowed,"没有待确认操作");
                    if(!s.commit(pending,error)) throw std::runtime_error(error);
                    if(pending.command.op==Op::Relocate || !site(w,unit)) unit=w.primary;
                    pending=Preview{};
                    write("已执行并保存\n"+summary(w,unit));continue;
                }
                auto display=report(w,unit,verb,in);
                if(!display.empty()) {write(display);continue;}
                require(!pending.allowed,"请先 yes 确认或 cancel 放弃");
                if(verb=="unit") {
                    auto id=integer(in); end(in);require(site(w,id)!=nullptr,"网点不存在");
                    unit=id;write(summary(w,id));continue;
                }
                if(verb=="fork") {
                    string slot;in>>slot;end(in);
                    if(!s.forkTo(storagePath(directory,slot),error)) throw std::runtime_error(error);
                    write("已另存快照\n");continue;
                }
                if(verb=="next" || verb=="decision" || verb=="hours" || verb=="days" || verb=="until") {
                    Tick target=verb=="decision"?nextDecision(w,unit):nextEvent(w);
                    if(verb=="hours" || verb=="days") target=w.now+Tick(integer(in))*(verb=="days"?Day:4);
                    if(verb=="until") {
                        int y=0,m=0,d=0;char a=0,b=0;
                        require(bool(in>>y>>a>>m>>b>>d) && a=='-' && b=='-',"日期格式 YYYY-MM-DD");
                        target=at(y,m,d,8);
                    }
                    end(in);
                    if(!s.advanceTo(target,w.revision,error)) throw std::runtime_error(error);
                    write(summary(w,unit));continue;
                }
                pending=s.preview(parse(w,unit,verb,in));
                require(pending.allowed,pending.reason);
                write("预览  "+pending.effect+"  现金 "+cash(w,pending.before)+" → "+cash(w,pending.after)+
                    "  利润变化 "+cash(w,pending.profit)+"\nyes 确认 / cancel 放弃\n");
            } catch(const std::exception& e) {write("未执行  "+string(e.what())+"\n");}
        }
        return 0;
    } catch(const std::exception& e) {write(string(e.what())+"\n");return 2;}
}
} // namespace world
