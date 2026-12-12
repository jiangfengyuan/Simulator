#include "sim.hpp"

#include <algorithm>
#include <stdexcept>

namespace sim {
namespace {
using Money = long long;
const Money ceiling = 1000000000000000LL;
const int term = 26;
struct Industry {
    const char* id;
    const char* name;
    const char* contract;
    int outlay, margin, lag, overhead, phase;
};
// Prototype terms for a small operator. Amounts in whole yuan, lag in weeks.
const Industry catalog[] = {
    {"agriculture","农林牧渔","农产品供货",9000,7900,2,2800,0},
    {"mining","采矿与原料","矿料交运",18500,11700,3,5100,1},
    {"manufacturing","制造加工","零部件加工",15000,10200,2,4300,2},
    {"energy","能源与公用事业","设备供能",17000,11100,2,4700,3},
    {"environment","水务与环保","再生资源处理",11500,8900,2,3600,4},
    {"construction","建筑与工程","工程分包",21000,13200,3,5700,5},
    {"wholesale","批发与贸易","大宗到货",15400,9000,1,3500,0},
    {"retail","零售与电商","门店团购",7600,6800,0,2400,1},
    {"logistics","交通运输与仓储","城际配送",12500,9400,1,3900,2},
    {"food","餐饮与食品服务","团餐预订",6700,6900,0,2900,3},
    {"hospitality","住宿与旅游","团体接待",7100,7800,1,3200,4},
    {"software","软件与信息服务","软件交付",8500,9300,2,3500,5},
    {"telecom","通信与网络","网络运维",10500,9000,2,3400,0},
    {"finance","金融与保险服务","客户服务委托",8200,9200,2,3700,1},
    {"property","房地产经营","物业服务",12600,9700,2,4100,2},
    {"rental","租赁与商务服务","设备租赁",10300,8500,1,3300,3},
    {"research","科研与技术服务","样品检测",8900,10800,3,4200,4},
    {"personal","居民服务与维修","设备维保",5800,6600,0,2050,5},
    {"education","教育与培训","企业培训",6300,7700,1,2700,0},
    {"health","医疗健康与照护","企业体检",9400,9000,2,3400,1},
    {"media","文化传媒与创意","内容制作",7300,8600,2,3200,2},
    {"sport","体育与娱乐","团体活动",6400,7500,1,2850,3}
};
const Industry* findIndustry(const std::string& id) {
    for (const auto& i : catalog) if (id == i.id) return &i;
    return nullptr;
}
const Business* holding(const State& s, const std::string& id) {
    for (const auto& b : s.businesses) if (b.sector == id) return &b;
    return nullptr;
}
Business* holding(State& s, const std::string& id) {
    for (auto& b : s.businesses) if (b.sector == id) return &b;
    return nullptr;
}
bool positiveAmount(const std::string& text, Money& value) {
    value = 0;
    if (text.empty()) return false;
    for (char c : text) {
        if (c < '0' || c > '9' || value > (ceiling - (c-'0')) / 10) return false;
        value = value * 10 + c - '0';
    }
    return value > 0;
}
std::string yuan(Money n) { return std::to_string(n) + " 元"; }
int demand(const Industry& i, int week, int market) {
    static const int cycle[] = {100, 110, 104, 94, 90, 98};
    return cycle[(week - 1 + i.phase) % 6] + market * 25;
}
struct Offer { Money cost, price; int due; };
Offer offer(const State& s, const Industry& i, bool rush) {
    const int level = holding(s, s.home)->level;
    const Money scale = 100 + 30 * (level - 1);
    const Money cost = (i.outlay * scale / 100) * (rush ? 170 : 100) / 100;
    const Money margin = (i.margin * scale / 100) * demand(i,s.week,s.market) / 100;
    return {cost, cost + margin * (rush ? 140 : 100) / 100,
            s.week + i.lag + (rush ? 1 : 0)};
}
std::string describe(const Offer& o) {
    if (o.due >= maxWeek) return "收款周超出可结算范围";
    return "立即垫付 " + yuan(o.cost) + "，第 " + std::to_string(o.due) +
           " 周结算时收款 " + yuan(o.price);
}
Money bills(const State& s, const Industry& i) {
    return i.overhead + (holding(s,s.home)->level-1) * i.overhead / 4;
}
Money interest(const State& s) { return (s.debt + 99) / 100; }
Money distributions(const State& s) {
    Money income = 0;
    for (const auto& b : s.businesses) {
        if (b.sector == s.home) continue;
        const auto& i = *findIndustry(b.sector);
        income += (i.margin - i.overhead) * b.level * b.stake *
            static_cast<Money>(demand(i,s.week,s.market)) / 40000;
    }
    return income;
}
Money valueOf(const Industry& i) { return 3LL * i.outlay + i.overhead * 2; }
struct EntryCosts { Money expand, acquire, invest; };
EntryCosts entryCosts(const Industry& i, const Business* b) {
    const Money base = valueOf(i);
    const int stake = b ? b->stake : 0;
    return {b ? base * (1+b->level) / 2 : base,
            (base * 16 / 10) * (100 - stake) / 100, base / 5};
}
std::string goals(const State& s) {
    return "第 26 周结算时，现金目标 180000 元（当前 " + yuan(s.cash) +
        "），贷款需清零（当前 " + yuan(s.debt) + "），已回款订单 " +
        std::to_string(s.completed) + "/10。";
}
Money sumReceipts(const State& s, int through) {
    Money total = 0;
    for (const auto& r : s.receipts) if (r.due <= through) total += r.amount;
    return total;
}
const char* modeName(Mode m) {
    return m == Mode::Challenge ? "期限挑战" : m == Mode::Sandbox ? "沙盒" : "开发沙盒";
}
} // namespace

IndustryProfile industryProfile(const std::string& id) {
    const Industry* i = findIndustry(id);
    if (!i) throw std::invalid_argument("未知行业");
    return {i->id, i->name, i->contract, i->outlay, i->margin, i->lag, i->overhead, i->phase};
}

FirstWeekQuote firstWeekQuote(const std::string& id, bool rush) {
    const State opening = start(id); // validates id
    const Industry& i = *findIndustry(id);
    const Offer o = offer(opening, i, rush);
    const Money overhead = bills(opening, i);
    const Money signedCash = opening.cash - o.cost;
    return {opening.cash, o.cost, o.price, o.due, overhead, signedCash,
            signedCash + (o.due == opening.week ? o.price : 0) - overhead};
}

const std::vector<Sector>& sectors() {
    static const std::vector<Sector> list = [] {
        std::vector<Sector> v;
        for (const auto& i : catalog) v.push_back({i.id,i.name});
        return v;
    }();
    return list;
}
State start(const std::string& id) {
    if (!findIndustry(id)) throw std::invalid_argument("未知行业");
    State s;
    s.home = id;
    s.businesses.push_back({id,1,100});
    return s;
}
bool challengeEnded(const State& s) { return s.won || s.ended; }
bool challengeWon(const State& s) { return s.won; }
bool valid(const State& s) {
    if (s.week < 1 || s.week > maxWeek || !findIndustry(s.home) ||
        s.cash < -ceiling || s.cash > ceiling || s.debt < 0 || s.debt > 60000 ||
        s.completed < 0 || s.completed >= s.week ||
        s.businesses.empty() || s.businesses.size() > sectors().size() ||
        s.receipts.size() > 5) return false;
    if (s.mode != Mode::Challenge && s.mode != Mode::Sandbox && s.mode != Mode::Developer)
        return false;
    if (s.market < -1 || s.market > 1 || (s.mode != Mode::Developer && s.market != 0))
        return false;
    if (s.mode == Mode::Challenge) {
        if (s.week > term + 1 || (s.week == term+1 && !s.ended) ||
            (s.won && (!s.ended || s.week != term+1)) ||
            (!s.ended && s.cash < 0) ||
            (s.ended && !s.won && s.week <= term && s.cash >= 0)) return false;
        if (s.week == term+1 &&
            s.won != (s.cash >= 180000 && s.debt == 0 && s.completed >= 10)) return false;
    } else if (!s.won || s.ended || s.week <= term) return false;
    const Business* home = nullptr;
    for (std::size_t k = 0; k < s.businesses.size(); ++k) {
        const auto& b = s.businesses[k];
        if (!findIndustry(b.sector) || b.level < 1 || b.level > 5 ||
            b.stake < 20 || b.stake > 100 || b.stake % 20 != 0) return false;
        if (b.sector == s.home) home = &b;
        for (std::size_t j = 0; j < k; ++j)
            if (s.businesses[j].sector == b.sector) return false;
    }
    if (!home || home->stake != 100) return false;
    for (const auto& r : s.receipts)
        if (r.due < s.week || r.due > s.week + 4 || r.amount <= 0 || r.amount > 1000000)
            return false;
    // An invoice exists for each order that has not yet been paid.
    if (s.completed + static_cast<int>(s.receipts.size()) > s.week - (s.ordered ? 0 : 1))
        return false;
    return !s.ordered || !s.receipts.empty();
}

std::vector<std::string> desk(const State& s) {
    if (!valid(s)) return {"存档状态无效。"};
    const auto& i = *findIndustry(s.home);
    std::vector<std::string> v;
    if (s.ended) {
        v.push_back(s.won ? "结案来信：挑战达标。可带着这家公司进入 sandbox 或 developer。"
                         : "结案来信：本轮挑战已结束，可重新创办企业。");
        v.push_back(goals(s));
        return v;
    }
    v.push_back("订单 · " + std::string(i.contract) + (s.ordered ?
        "，本周已签约。" : "，每周可选择一单。"));
    if (!s.ordered) {
        v.push_back("  standard 普通单：" + describe(offer(s,i,false)) + "。");
        v.push_back("  rush 加急大单：" + describe(offer(s,i,true)) + "。");
    }
    v.push_back("来信 · " + std::string(i.name) + "本周订单毛利系数 " +
        std::to_string(demand(i,s.week,s.market)) + "%，下周 " +
        std::to_string(demand(i,s.week+1,s.market)) + "%。已签合同价格不变。");
    v.push_back("账单 · 本周运营费 " + yuan(bills(s,i)) + "，贷款利息 " +
        yuan(interest(s)) + "。本周到期款 " + yuan(sumReceipts(s,s.week)) +
        "，跨行业经营分成 " + yuan(distributions(s)) + "。");
    for (const auto& r : s.receipts)
        v.push_back("  应收款：第 " + std::to_string(r.due) + " 周结算收 " + yuan(r.amount) + "。");
    v.push_back("第 " + std::to_string(s.week) + " 周 · " + modeName(s.mode) +
        " · 现金 " + yuan(s.cash) + " · 贷款 " + yuan(s.debt) + "。");
    for (const auto& b : s.businesses)
        v.push_back("  " + std::string(findIndustry(b.sector)->name) +
            (b.sector == s.home ? "（主营）" : "") + " · 等级 " +
            std::to_string(b.level) + " · 持股 " + std::to_string(b.stake) + "%。");
    if (s.mode == Mode::Challenge) v.push_back(goals(s));
    if (s.mode == Mode::Developer)
        v.push_back(std::string("开发沙盒市场条件：") +
            (s.market < 0 ? "低迷" : s.market > 0 ? "旺盛" : "正常") + "。");
    return v;
}

static std::string applyAction(State& s, const std::string& verb, const std::string& arg, bool& ok) {
    ok = false;
    if (!valid(s)) return "状态无效。";
    if (verb == "sandbox" || verb == "developer") {
        if (!s.won || !s.ended || s.mode != Mode::Challenge)
            return "只能在挑战达标后选择一次续玩模式。";
        s.mode = verb == "sandbox" ? Mode::Sandbox : Mode::Developer;
        s.ended = false;
        if (s.mode == Mode::Sandbox) s.market = 0;
        ok = true;
        return "已进入" + std::string(modeName(s.mode)) + "，公司资产和订单已保留。";
    }
    if (s.ended) return "挑战已结束。";
    if (verb == "focus") {
        const auto* b = holding(s,arg);
        if (!b || b->stake != 100) return "只能切换至已全资持有的业务。";
        if (arg == s.home) return "这已经是当前主营。";
        if (s.ordered) return "本周订单已签，须在下周签单前切换主营。";
        s.home = arg; ok = true;
        return "主营已切换为" + std::string(findIndustry(arg)->name) +
            "。本周订单和运营费按新主营计算，原主营转为经营分成，既有应收款不变。";
    }
    if (verb == "market") {
        if (s.mode != Mode::Developer) return "只有开发沙盒可调整市场。";
        if (arg != "low" && arg != "normal" && arg != "high") return "请选择 low、normal 或 high。";
        s.market = arg == "low" ? -1 : arg == "high" ? 1 : 0;
        ok = true;
        return "市场条件已调整，影响新订单和此后的经营分成。现有应收款不变。";
    }
    if (verb == "order") {
        if (arg != "standard" && arg != "rush") return "请选择 standard 或 rush 订单。";
        if (s.ordered) return "本周已经签过订单。";
        const auto o = offer(s,*findIndustry(s.home),arg == "rush");
        if (o.due >= maxWeek) return "收款周超出可结算范围。";
        if (s.cash < o.cost) return "垫付款不足，需要 " + yuan(o.cost) + "。";
        s.receipts.push_back({o.due,o.price});
        s.cash -= o.cost;
        s.ordered = true;
        ok = true;
        return "已签约：" + describe(o) + "。";
    }
    if (verb == "borrow" || verb == "repay" || verb == "grant") {
        Money amount;
        if (verb == "grant" && !arg.empty() && arg[0] == '-') {
            if (s.mode != Mode::Developer) return "只有开发沙盒可减资。";
            if (!positiveAmount(arg.substr(1),amount) || amount > s.cash)
                return "请输入有效减资金额，且不可超过现有现金。";
            s.cash -= amount; ok = true;
            return "开发减资 " + yuan(amount) + "。";
        }
        if (!positiveAmount(arg,amount)) return "请输入正整数金额（元）。";
        if (verb == "grant") {
            if (s.mode != Mode::Developer) return "只有开发沙盒可注资。";
            if (s.cash > ceiling - amount) return "超过现金上限。";
            s.cash += amount;
            ok = true;
            return "开发注资 " + yuan(amount) + "。";
        }
        if (verb == "borrow") {
            if (amount > 60000 - s.debt) return "贷款额度剩余 " + yuan(60000-s.debt) + "。";
            if (s.cash > ceiling - amount) return "超过现金上限。";
            s.cash += amount; s.debt += amount;
            ok = true;
            return "贷款到账 " + yuan(amount) + "，未还本金每周计息 1%，不足一元进一元。";
        }
        if (amount > s.cash || amount > s.debt) return "还款不可超过现有现金或欠款。";
        s.cash -= amount; s.debt -= amount;
        ok = true;
        return "已还本金 " + yuan(amount) + "。";
    }
    if (verb == "quote" || verb == "expand" || verb == "acquire" || verb == "invest") {
        const auto* i = findIndustry(arg);
        if (!i) return "未知行业。请输入行业列表中的英文代码。";
        auto* b = holding(s,arg);
        const auto c = entryCosts(*i,b);
        if (verb == "quote") {
            ok = true;
            return std::string(i->name) + " · 扩张：" +
                (b && (b->stake != 100 || b->level == 5) ? "不可用" : yuan(c.expand)) +
                " · 收购：" + (b && b->stake == 100 ? "已全资持有" : yuan(c.acquire)) +
                " · 投资 20%：" + (b && b->stake == 100 ? "已全资持有" : yuan(c.invest)) + "。";
        }
        const Money cost = verb == "expand" ? c.expand : verb == "acquire" ? c.acquire : c.invest;
        if (verb == "expand" && b && (b->level >= 5 || b->stake != 100))
            return "扩张现有企业须全资持有，等级上限为 5。";
        if (verb != "expand" && b && b->stake == 100) return "该业务已全资持有。";
        if (cost > s.cash) return "资金不足，本次需要 " + yuan(cost) + "。";
        if (!b) {
            s.businesses.push_back({arg,1,0});
            b = &s.businesses.back();
        }
        if (verb == "expand") {
            if (b->stake == 100) ++b->level;
            b->stake = 100;
        } else if (verb == "acquire") {
            b->stake = 100; b->level = std::max(2,b->level);
        } else b->stake += 20;
        s.cash -= cost;
        ok = true;
        return std::string(i->name) + "交易完成，支出 " + yuan(cost) + "，现持股 " +
            std::to_string(b->stake) + "%，业务等级 " + std::to_string(b->level) + "。";
    }
    if (verb == "next") {
        const auto& i = *findIndustry(s.home);
        const Money closing = s.cash + sumReceipts(s,s.week) + distributions(s) -
            bills(s,i) - interest(s);
        ok = true;
        return "按当前安排，本周预计期末现金 " + yuan(std::max(-ceiling,std::min(ceiling,closing))) +
            (closing < 0 && s.mode == Mode::Challenge ? "，资金链将断裂。可先筹资。" :
            (s.ordered ? "。可手动结算本周。" : "。可选订单，或直接手动结算。"));
    }
    return "未知操作。";
}

bool tryAct(State& s, const std::string& verb, const std::string& arg, std::string& message) {
    bool ok = false;
    message = applyAction(s,verb,arg,ok);
    return ok;
}
std::string act(State& s, const std::string& verb, const std::string& arg) {
    std::string message;
    tryAct(s,verb,arg,message);
    return message;
}

std::string settle(State& s) {
    if (!valid(s)) return "状态无效。";
    if (s.ended) return "挑战已结束。";
    if (s.week >= maxWeek) return "已到达模拟器可记录的周数上限。";
    const auto& i = *findIndustry(s.home);
    const int week = s.week;
    const Money received = sumReceipts(s,week), fees = bills(s,i), loanCost = interest(s),
                income = distributions(s);
    const auto keep = std::remove_if(s.receipts.begin(),s.receipts.end(),
                                     [week](const Receipt& r){return r.due <= week;});
    s.completed += static_cast<int>(s.receipts.end() - keep);
    s.receipts.erase(keep,s.receipts.end());
    s.cash = std::max(-ceiling,std::min(ceiling,s.cash+received+income-fees-loanCost));
    ++s.week;
    s.ordered = false;
    std::string result = "第 " + std::to_string(week) + " 周结算：收款 " + yuan(received) +
        "，分成 " + yuan(income) + "，运营费 " + yuan(fees) + "，利息 " + yuan(loanCost) +
        "。期末现金 " + yuan(s.cash) + "。";
    if (s.mode == Mode::Challenge) {
        if (s.cash < 0) {
            s.ended = true;
            result += "现金不足以支付本周账单，企业停止经营，挑战结束。";
        } else if (week == term) {
            s.ended = true;
            s.won = s.cash >= 180000 && s.debt == 0 && s.completed >= 10;
            result += s.won ? "挑战达标。请选择 sandbox 或 developer 延续经营。"
                            : "挑战到期，未满足全部经营目标。";
        }
    }
    return result;
}
} // namespace sim
