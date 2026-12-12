#include "app.hpp"

#include "sim.hpp"

#include <algorithm>
#include <iostream>

namespace gui {
namespace {
const SDL_Color Ink = rgb(31, 45, 57);
const SDL_Color Muted = rgb(92, 108, 116);
const SDL_Color Teal = rgb(25, 126, 119);
const SDL_Color TealDark = rgb(20, 91, 88);
const SDL_Color Gold = rgb(224, 166, 66);
const SDL_Color Warn = rgb(172, 66, 53);
const SDL_Color White = rgb(255, 255, 255);
const SDL_Color Line = rgb(205, 213, 211);
const SDL_Color Paper = rgb(249, 248, 243);

std::string proposalName(const group::Proposal& proposal) {
    if (proposal.command.verb == "order") return std::string(proposal.command.arg == "rush" ? "加急签单" : "普通签单") + " · 数量 " + std::to_string(proposal.command.terms.units);
    if (proposal.command.verb == "resource") return "采购补货 " + std::to_string(proposal.command.amount) + " 单位";
    if (proposal.command.verb == "borrow") return "借款 " + formatMoney(proposal.command.amount);
    if (proposal.command.verb == "hold") return "保留现金 · 本周不行动";
    return proposal.command.verb;
}

std::string filename(const std::string& path) {
    return path.substr(path.find_last_of("/\\") + 1);
}

std::string guiSlot(const std::string& name) {
    if (name.size() <= 12 || name.compare(0, 4, "gui-") || name.compare(name.size()-8, 8, ".sqlite3")) return {};
    const auto slot = name.substr(4, name.size()-12);
    return validSlot(slot) ? slot : std::string{};
}

bool different(const play::Comparison& row) {
    if (!row.hasLeft || !row.hasRight) return false;
    const auto& a = row.left;
    const auto& b = row.right;
    return a.close != b.close || a.receipts != b.receipts || a.open != b.open ||
           a.collected != b.collected || a.expenses != b.expenses ||
           a.interest != b.interest || a.payablesPaid != b.payablesPaid;
}
std::string differenceText(const play::Comparison& row) {
    const auto& a=row.left;
    const auto& b=row.right;
    if (a.close!=b.close) return "期末现金差 "+formatMoney(a.close-b.close);
    if (a.receipts!=b.receipts) return "尾款差 "+formatMoney(a.receipts-b.receipts);
    if (a.expenses!=b.expenses) return "运营费差 "+formatMoney(a.expenses-b.expenses);
    if (a.interest!=b.interest) return "利息差 "+formatMoney(a.interest-b.interest);
    if (a.payablesPaid!=b.payablesPaid) return "供应商付款差 "+formatMoney(a.payablesPaid-b.payablesPaid);
    if (a.collected!=b.collected) return "到账订单差 "+std::to_string(a.collected-b.collected)+" 单";
    return "期初现金差 "+formatMoney(a.open-b.open);
}

// The last 104 reports in memory can cover different periods on two branches.
// Read the same week interval from both archives before labelling a side missing.
struct ComparisonHistory {
    std::string current, comparison, error;
    long long revision = -1;
    SDL_Time modified = -1;
    std::unique_ptr<play::Session> other;
    std::vector<play::Comparison> recent;
    play::Comparison divergence;
    int searchEnd = 0, page = 0;

    std::vector<play::Comparison> read(const play::Session& left, int start, int end) {
        group::State a, b;
        const auto count = static_cast<std::size_t>(end - start + 1);
        if (!left.reports(start, count, a.reports, error) || !other->reports(start, count, b.reports, error)) return {};
        auto rows = play::compareWeeks(a, b);
        while (!rows.empty() && rows.back().week > end) rows.pop_back();
        return rows;
    }

    void refresh(const Game& game, const std::string& path) {
        SDL_PathInfo info{};
        const auto stamp = SDL_GetPathInfo(path.c_str(), &info) ? info.modify_time : SDL_Time(-1);
        if (current != game.savePath() || comparison != path || revision != game.state().revision || modified != stamp) {
            current = game.savePath(); comparison = path; revision = game.state().revision; modified = stamp;
            other.reset(new play::Session); recent.clear(); divergence = {}; searchEnd = 0; page = 0; error.clear();
            if (!other->open(path, error)) return;
            const auto& theirs = other->query();
            const int end = std::max(game.state().week, theirs.week) - 1;
            if (end > 0) recent = read(game.session(), std::max(1, end-11), end);
            searchEnd = std::min(game.state().week, theirs.week)-1;
        }
        if (searchEnd < 1 || !error.empty()) return;
        const int start = std::max({1, searchEnd-127, game.state().historyStart, other->query().historyStart});
        if (start > searchEnd) { searchEnd = 0; return; }
        const auto rows = read(game.session(), start, searchEnd);
        searchEnd = start-1;
        for (auto row = rows.rbegin(); row != rows.rend(); ++row) {
            if (different(*row)) { divergence = *row; searchEnd = 0; break; }
        }
    }
};

struct ManagerHistory {
    std::string file, error;
    int unit = 0, page = 0;
    long long revision = -1, end = 0;
    std::vector<group::Audit> matches;
    static constexpr int pageSize = 4;

    void append(const std::vector<group::Audit>& entries) {
        for (auto it = entries.rbegin(); it != entries.rend(); ++it)
            if (it->unit == unit) matches.push_back(*it);
    }
    void refresh(const Game& game) {
        if (file != game.savePath() || revision != game.state().revision || unit != game.selectedCompany) {
            file = game.savePath(); revision = game.state().revision; unit = game.selectedCompany;
            matches.clear(); error.clear(); page = 0; end = game.state().auditBase;
            append(game.state().audit);
        }
        if (!error.empty() || end <= 0 || matches.size() > static_cast<std::size_t>((page+1)*pageSize)) return;
        const auto start = std::max(0LL, end-256);
        std::vector<group::Audit> entries;
        if (game.session().auditPage(start, static_cast<std::size_t>(end-start), entries, error)) {
            append(entries); end = start;
        }
    }
};
}

void App::managerPage() {
    const auto* current = game_->company(game_->selectedCompany);
    if (!current) return;
    renderer_->textClipped("经理工作台 · "+game_->companyName(game_->selectedCompany),22,120,width_-44.f,39,22,Ink);
    renderer_->text("可以自己谈客户合同，只把零售补货交给经理；接管不会撤销已签合同和收付款。", 23, 158, 14, Muted);
    companySelector(22, 188, 410);
    const float leftW = std::min(410.0f, width_ * 0.40f);
    panel(22, 240, leftW, height_ - 288, "授权范围与现金边界");
    button(policy_.resources ? "[x] 资源补货" : "[ ] 资源补货", 40, 279, 174, 36, [this] { policy_.resources = !policy_.resources; }, false, policy_.resources);
    button(policy_.orders ? "[x] 客户签单" : "[ ] 客户签单", 225, 279, 174, 36, [this] { policy_.orders = !policy_.orders; }, false, policy_.orders);
    button(policy_.finance ? "[x] 融资" : "[ ] 融资", 40, 324, 174, 36, [this] { policy_.finance = !policy_.finance; });
    button(policy_.approval ? "[x] 常规需审批" : "[ ] 常规免审批", 225, 324, 174, 36, [this] { policy_.approval = !policy_.approval; });
    inputField("单次支出上限（元）", Input::PolicyLimit, std::to_string(policy_.limit), 40, 374, 169);
    inputField("最低现金储备（元）", Input::PolicyReserve, std::to_string(policy_.reserve), 225, 374, 169);
    renderer_->text("产能授权 " + std::to_string(policy_.capacity) + "% · 优先级 " + std::to_string(policy_.priority), 41, 453, 14, Ink);
    button("产能 -10", 40, 483, 105, 34, [this] { policy_.capacity = std::max(0, policy_.capacity - 10); });
    button("产能 +10", 153, 483, 105, 34, [this] { policy_.capacity = std::min(100, policy_.capacity + 10); });
    button("优先 -", 266, 483, 72, 34, [this] { policy_.priority = std::max(0, policy_.priority - 1); });
    button("优先 +", 345, 483, 72, 34, [this] { policy_.priority = std::min(100, policy_.priority + 1); });
    button("仅授权零售补货", 40, 530, 331, 40, [this] {
        const auto* current = game_->company(game_->selectedCompany);
        if (!current) return;
        policy_ = current->policy;
        policy_.orders = false;
        policy_.resources = true;
        policy_.finance = false;
        policy_.approval = false;
        policy_.capacity = 100;
        policy_.limit = 10000;
        policy_.reserve = 20000;
        game_->notify("已填入零售补货授权草案；仍需预览并确认");
    });
    button("读取当前授权", 40, 580, 158, 36, [this] {
        if (const auto* current = game_->company(game_->selectedCompany)) policy_ = current->policy;
    });
    button("预览授权变更", 213, 580, 158, 36, [this] {
        group::Command command;
        command.verb = "policy";
        command.company = game_->selectedCompany;
        command.policy = policy_;
        game_->preview(command);
    }, false, true);
    renderer_->text("当前生效：" + std::string(current->policy.resources ? "补货 " : "") + (current->policy.orders ? "签单 " : "") + (current->policy.finance ? "融资" : "") + "\n储备 " + formatMoney(current->policy.reserve) + " · 上限 " + formatMoney(current->policy.limit), 41, 632, 13, TealDark, static_cast<int>(leftW - 38));

    const float rightX = 42 + leftW, rightW = width_ - rightX - 22;
    const auto desk = game_->desk();
    const int wrap=static_cast<int>(rightW-32);
    auto explanation=[&](const group::Proposal& p) {
        return "理由："+p.reason+"\n备选："+p.alternative+" · 预计现金影响 "+formatMoney(p.expected)+" · 保留储备 "+formatMoney(current->policy.reserve);
    };
    float details=0;
    for(const auto& p:desk.proposals) details+=47+renderer_->measure(explanation(p),12,wrap).height;
    const float buttons=std::max(379.f,237.f+details);
    panel(rightX,188,rightW,buttons-143,"本周提案 · 为什么做、放弃什么");
    if (desk.proposals.empty()) {
        renderer_->text("无待执行提案。检查授权范围，或本周已经完成经理动作。", rightX + 16, 230, 14, Muted, static_cast<int>(rightW - 32));
    }
    float py = 228;
    for (const auto& proposal : desk.proposals) {
        const char* status=current->dismissed?" · 已驳回":proposal.command.verb=="hold"?"":proposal.needsApproval?
            (current->approved?" · 已批准，结算时复核":" · 需批准"):" · 结算时执行";
        renderer_->text(proposalName(proposal)+status,rightX+16,py,15,TealDark,wrap);
        py+=47+renderer_->text(explanation(proposal),rightX+16,py+34,12,Ink,wrap).height;
    }
    const bool idle=desk.proposals.empty() || desk.proposals.front().command.verb=="hold";
    button("批准提案",rightX+16,buttons,128,34,[this]{previewCommand("approve");},idle);
    button("驳回本周",rightX+153,buttons,128,34,[this]{previewCommand("dismiss");},idle);
    button("随时接管",rightX+290,buttons,128,34,[this]{previewCommand("takeover");});
    panel(rightX,buttons+59,rightW,std::max(320.f,height_-buttons-107),"经理日志 · 实际结果与合同编号");
    static ManagerHistory history;
    history.refresh(*game_);
    const auto& audit = history.matches;
    float ay=buttons+105;
    int shown = 0;
    const std::size_t first = static_cast<std::size_t>(history.page)*ManagerHistory::pageSize;
    for (std::size_t i=first; i<audit.size() && shown<ManagerHistory::pageSize; ++i) {
        const auto* item=&audit[i];
        renderer_->text("W" + std::to_string(item->week) + " · " + item->actor + " / " + item->action + " / " + item->status + (item->contract ? " · 合同 #" + std::to_string(item->contract) : ""), rightX + 16, ay, 13, item->status == "executed" || item->status == "collected" ? TealDark : Ink, static_cast<int>(rightW - 32));
        const std::string alternate=item->alternative.empty() || item->action=="approve"?"":" · 备选 "+item->alternative;
        ay+=game_->textScale>100?31:23;
        ay+=8+renderer_->text(item->reason+alternate+" · 预计 "+formatMoney(item->expected)+" · 实际 "+formatMoney(item->actual),rightX+16,ay,11,Muted,wrap).height;
        ++shown;
    }
    if (!shown) renderer_->text(!history.error.empty() ? history.error : history.end>0 ?
        "正在读取以前的记录…" : "该业务还没有审批或经营记录。", rightX + 16, ay, 14, Muted);
    ay=std::max(ay+8,buttons+180);
    button("较新日志", rightX+16, ay, 130, 32, [] { --history.page; }, history.page==0);
    button("较早日志", rightX+155, ay, 130, 32, [] { ++history.page; }, audit.size()<=first+ManagerHistory::pageSize);
}

void App::groupPage() {
    heading("集团经营 · 比较控制方式与组织影响", 22, 124, 24);
    renderer_->text("自建、扩容、少数股权投资与收购都从同一会话独立预览；资金池共享钱包只合计一次。", 23, 158, 14, Muted);
    const float treeW = std::min(350.0f, width_ * 0.34f);
    panel(22, 194, treeW, std::max(height_ - 242.0f, 52.0f + 84.0f * static_cast<float>(game_->state().companies.size())), "公司树 · 持股 / 组织 / 钱包");
    float cy = 238;
    for (const auto& company : game_->state().companies) {
        const bool selected = company.id == game_->selectedCompany;
        renderer_->rectangle(36, cy, treeW - 28, 76, selected ? rgb(219, 237, 230) : White);
        renderer_->rectangle(36, cy, treeW - 28, 76, selected ? Teal : Line, false);
        renderer_->textClipped(std::string(company.id == 1 ? "▾ " : "  └ ")+game_->companyName(company.id),46,cy+3,treeW-48,28,14,Ink);
        renderer_->text("持股 " + std::to_string(group::stake(game_->state(), company.id)) + "% · " + orgName(company.org), 46, cy + 32, 12, Muted, static_cast<int>(treeW - 48));
        renderer_->text("钱包 " + formatMoney(group::usable(game_->state(), company.id)), 46, cy + 53, 12, TealDark);
        hotspots_.push_back({{36, cy + renderer_->offsetY(), treeW - 28, 76}, [this, id=company.id] {
            if (const auto* selected = game_->company(id)) { game_->selectedCompany = id; policy_ = selected->policy; }
        }, game_->companyName(company.id), false});
        cy += 84;
    }
    const float x = 42 + treeW, w = width_ - x - 22;
    panel(x, 194, w, 119, "进入方式比较 · 行业 " + groupSector_);
    button("切换行业", x + w - 148, 204, 130, 32, [this] {
        const auto& sectors = sim::sectors();
        for (std::size_t i = 0; i < sectors.size(); ++i) if (sectors[i].id == groupSector_) { groupSector_ = sectors[(i + 1) % sectors.size()].id; break; }
    });
    const std::string verbs[] = {"expand", "upgrade", "invest", "acquire"};
    const std::string labels[] = {"自建全资", "已有业务扩容", "少数股权 20%", "收购剩余股权"};
    const float actionW = (w - 42) / 4;
    for (int i = 0; i < 4; ++i) {
        group::Command command;
        command.verb = verbs[i];
        command.arg = groupSector_;
        command.company = game_->selectedCompany;
        command.amount = i == 1 ? 1 : 0;
        const auto preview = game_->session().preview(command);
        const float ax = x + 12 + i * actionW;
        renderer_->text(labels[i], ax, 248, 13, Ink, static_cast<int>(actionW - 12));
        renderer_->text(preview.effects().allowed ? formatMoney(preview.effects().after) : "不可用", ax, 271, 12, preview.effects().allowed ? TealDark : Warn, static_cast<int>(actionW - 12));
        button("预览", ax, 287, actionW - 10, 28, [this, command] { game_->preview(command); }, false, i == 0);
    }
    panel(x, 327, w, 183, "组织变更 · 独立 / 资金池 / 并入总部");
    renderer_->text("集团现金（共享钱包去重） " + formatMoney(game_->desk().groupCash), x + w - 340, 342, 12, TealDark, 324);
    const auto* selected = game_->company(game_->selectedCompany);
    renderer_->text(selected ? game_->companyName(selected->id) + " · " + orgName(selected->org) : "", x + 16, 367, 15, TealDark);
    renderer_->text("独立：单独钱包和债务。资金池：共享余额但法人独立。并入：总部承接现金、债务、合同与产能。", x + 16, 395, 13, Muted, static_cast<int>(w - 32));
    button("预览加入资金池", x + 16, 443, 165, 38, [this] { previewCommand("pool"); }, !selected || selected->org == group::Org::Pool);
    button("预览退出资金池", x + 191, 443, 165, 38, [this] { previewCommand("leave"); }, !selected || selected->org != group::Org::Pool);
    button("预览并入总部", x + 366, 443, 165, 38, [this] { previewCommand("merge"); }, !selected || game_->selectedCompany == 1 || selected->org == group::Org::Division);
    panel(x, 524, w, std::max(275, height_ - 572), "存档分支与经营筹资");
    inputField("新分支槽名", Input::Branch, branchSlot_, x + 16, 560, 190);
    button("创建存档分支", x + 218, 581, 158, 38, [this] {
        std::string error;
        if (game_->forkTo(branchSlot_, error)) game_->notify("已创建分支 " + branchSlot_ + "；当前仍留在原档");
        else game_->notify(error.empty() ? "分支名无效或文件已存在" : error, true);
    });
    inputField("金额（元）", Input::Amount, std::to_string(amount_), x + 16, 630, 190);
    button("借款预览", x + 218, 651, 108, 34, [this] { previewCommand("borrow", "", amount_); });
    button("还款预览", x + 336, 651, 108, 34, [this] { previewCommand("repay", "", amount_); });
    button("现款补货 1 单位", x + 16, 699, 137, 34, [this] { previewCommand("resource", "", 1); });
    button("赊购 1 单位", x + 163, 699, 157, 34, [this] { previewCommand("credit-resource", "", 1); });
    const bool canTransfer = selected && selected->id != 1 && selected->org != group::Org::Division &&
                             group::stake(game_->state(), selected->id) > 50;
    button("总部拨款至选中公司", x + 16, 748, 179, 38, [this] { previewCommand("fund", "", amount_); }, !canTransfer);
    button("分红预览", x + 204, 748, 121, 38, [this] { previewCommand("dividend", "", amount_); }, !canTransfer);
    button("设置周预算", x + 334, 748, 126, 38, [this] { previewCommand("budget", "", amount_); }, !selected);
}

void App::reportsPage() {
    heading("周报与账簿 · 实际结算记录", 22, 124, 24);
    renderer_->text("预测不会写入这里。尾款、供应商付款、费用和利息均按公司及发生周追查。", 23, 158, 14, Muted);
    static std::string reportFile;
    static long long reportRevision = -1;
    static int reportPage = 0, fetchedPage = -1;
    static std::vector<group::Report> reports;
    static std::string reportError;
    if (reportFile!=game_->savePath() || reportRevision!=game_->state().revision) {
        reportFile=game_->savePath(); reportRevision=game_->state().revision;
        reportPage=0; fetchedPage=-1;
    }
    const int endWeek=game_->state().week-1-reportPage*4;
    const int firstWeek=std::max(game_->state().historyStart,endWeek-3);
    if (reportPage!=fetchedPage) {
        reports.clear(); reportError.clear(); fetchedPage=reportPage;
        if (endWeek>=firstWeek)
            game_->session().reports(firstWeek,static_cast<std::size_t>(endWeek-firstWeek+1),reports,reportError);
    }
    panel(22, 193, width_ - 44, 228, "实际周报");
    button("较新周报", width_-285, 199, 110, 28, [] { --reportPage; }, reportPage==0);
    button("较早周报", width_-165, 199, 110, 28, [] { ++reportPage; }, firstWeek<=game_->state().historyStart);
    const float widths[] = {0.08f, 0.18f, 0.16f, 0.15f, 0.15f, 0.12f, 0.16f};
    const std::string headers[] = {"周", "期初现金", "实际尾款", "运营费用", "供应商付款", "利息", "实际期末"};
    float cx = 36;
    for (int i = 0; i < 7; ++i) { renderer_->text(headers[i], cx, 233, 13, Muted); cx += (width_ - 72) * widths[i]; }
    if (reports.empty()) renderer_->text(reportError.empty() ? "所选周次无已结算的周报" : reportError, 37, 275, 16, Muted);
    float ry = 266;
    int shown = 0;
    for (auto report = reports.rbegin(); report != reports.rend() && shown < 4; ++report, ++shown) {
        const std::string values[] = {"W" + std::to_string(report->week), formatMoney(report->open), formatMoney(report->receipts), formatMoney(report->expenses), formatMoney(report->payablesPaid), formatMoney(report->interest), formatMoney(report->close)};
        cx = 36;
        for (int i = 0; i < 7; ++i) {
            const float cw = (width_ - 72) * widths[i];
            renderer_->text(values[i], cx, ry, 14, i == 6 ? TealDark : Ink, static_cast<int>(cw - 8));
            cx += cw;
        }
        ry += 37;
    }
    const auto challenge = game_->desk().challenge;
    panel(22, 435, (width_ - 54) / 2, height_ - 483, "挑战进度与具体原因");
    renderer_->text("目标：W" + std::to_string(challenge.deadline) + " 期末集团现金至少 " + formatMoney(challenge.requiredCash) + "、贷款为零、完成 " + std::to_string(challenge.requiredOrders) + " 单。", 38, 475, 13, Ink, static_cast<int>((width_ - 90) / 2));
    renderer_->text("当前：" + formatMoney(challenge.cash) + " · 贷款 " + formatMoney(challenge.debt) + " · 已完成 " + std::to_string(challenge.completed) + " 单", 38, 520, 14, challenge.targetsMet() ? TealDark : Ink, static_cast<int>((width_ - 90) / 2));
    renderer_->text("未到期供应商款 " + formatMoney(challenge.unpaidSuppliers) + "（单列，不冒充贷款）", 38, 553, 13, Muted, static_cast<int>((width_ - 90) / 2));
    if (game_->state().ended) {
        std::string reasons = game_->state().won ? "[达成] 现金、贷款和订单目标均已满足。" : "[失败] ";
        if (!game_->state().won) {
            if (challenge.cash < challenge.requiredCash) reasons += "现金低于目标；";
            if (challenge.debt != 0) reasons += "尚有贷款 " + formatMoney(challenge.debt) + "；";
            if (challenge.completed < challenge.requiredOrders) reasons += "完成订单不足，当前 " + std::to_string(challenge.completed) + " / " + std::to_string(challenge.requiredOrders) + " 单；";
            if (challenge.distressedUnit) reasons += "业务钱包失去清偿能力；";
        }
        renderer_->text(reasons, 38, 588, 15, game_->state().won ? TealDark : Warn, static_cast<int>((width_ - 90) / 2));
    }
    if (challenge.distressedUnit) renderer_->text("[!] 业务 #" + std::to_string(challenge.distressedUnit) + " 所用钱包无法付清账款。", 38, 634, 14, Warn, static_cast<int>((width_ - 90) / 2));
    const float rightX = 32 + (width_ - 54) / 2;
    panel(rightX, 435, (width_ - 54) / 2, height_ - 483, "应收应付与已结单据");
    float by = 477;
    int bills = 0;
    for (const auto& payable : game_->state().payables) {
        renderer_->text("供应商账单 #" + std::to_string(payable.id) + " · 业务 #" + std::to_string(payable.unit) + " · W" + std::to_string(payable.due) + " 到期 · " + formatMoney(payable.amount), rightX + 16, by, 13, Warn, static_cast<int>((width_ - 90) / 2));
        by += 29;
        if (++bills >= 4) break;
    }
    for (const auto& contract : game_->state().lastClosed) {
        renderer_->text("已收尾款 · 合同 #" + std::to_string(contract.id) + " · 签约法人 #" + std::to_string(contract.signer) + " · " + formatMoney(contract.total - contract.advance), rightX + 16, by, 13, TealDark, static_cast<int>((width_ - 90) / 2));
        by += 29;
        if (by > height_ - 80) break;
    }
    if (!bills && game_->state().lastClosed.empty()) renderer_->text("无未付账单；本周已结合同也会显示在这里。", rightX + 16, by, 13, Muted, static_cast<int>((width_ - 90) / 2));
}

void App::sandboxPage() {
    heading("挑战续玩与开发沙盒", 22, 124, 24);
    renderer_->text("分支从同一周复制；调整实验资金或市场只影响当前分支。相同周缺失的历史显示无记录。", 23, 158, 14, Muted);
    panel(22, 193, width_ - 44, 140, "当前存档 " + filename(game_->savePath()));
    play::Origin origin;
    std::string error;
    if (game_->session().origin(origin, error)) {
        renderer_->text(origin.known ? "来源存档 " + origin.sourceName + " · 第 " + std::to_string(origin.week) + " 周 / 修订 " + std::to_string(origin.revision) : "无记录 · 当前存档没有已知父分支", 39, 235, 14, Muted);
    }
    inputField("分支槽名", Input::Branch, branchSlot_, 39, 263, 190);
    inputField("对照槽名", Input::Compare, comparisonSlot_, 245, 263, 190);
    button("创建分支", 452, 284, 130, 38, [this] { std::string error; if (game_->forkTo(branchSlot_, error)) game_->notify("已创建 " + branchSlot_ + "，仍在原档"); else game_->notify(error, true); });
    button("打开对照分支", 594, 284, 150, 38, [this] { std::string error; game_->openBranch(comparisonSlot_, error); });
    button("打开直接父存档", 756, 284, 168, 38, [this, name=origin.sourceName] {
        if (name.empty() || name != filename(name) || name == "." || name == "..") return;
        auto options = game_->options();
        if (filename(options.savePath) != name) {
            const auto slash = game_->savePath().find_last_of("/\\");
            options.savePath = game_->savePath().substr(0, slash+1) + name;
        }
        options.slot = guiSlot(name);
        if (options.slot.empty()) options.slot = name;
        auto parent = std::unique_ptr<Game>(new Game(options));
        std::string error;
        if (!parent->open(error)) { game_->notify("无法打开父存档 " + name + " · " + error, true); return; }
        game_ = std::move(parent);
        policy_ = game_->state().companies.front().policy; scroll_ = 0; focus_ = -1;
    }, !origin.known);
    panel(22, 335, (width_ - 54) / 2, height_ - 383, "模式与实验");
    renderer_->text("当前 " + modeName(game_->state().mode) + (game_->state().mode != sim::Mode::Challenge ? "" :
        game_->state().ended ? (game_->state().won ? " · 挑战已通关" : " · 挑战失败") : " · 挑战进行中"), 39, 376, 15, TealDark);
    button("进入普通沙盒", 39, 414, 175, 40, [this] { previewCommand("sandbox"); }, !(game_->state().ended && game_->state().won && game_->state().mode == sim::Mode::Challenge));
    button("进入开发沙盒", 226, 414, 175, 40, [this] { previewCommand("developer"); }, !(game_->state().ended && game_->state().won && game_->state().mode == sim::Mode::Challenge));
    inputField("实验资金（正负元）", Input::Amount, std::to_string(amount_), 39, 475, 190);
    button("预览资金调整", 245, 496, 155, 38, [this] { previewCommand("grant", "", amount_); }, game_->state().mode != sim::Mode::Developer);
    button("低迷市场", 39, 551, 112, 36, [this] { previewCommand("market", "low"); }, game_->state().mode != sim::Mode::Developer);
    button("正常市场", 161, 551, 112, 36, [this] { previewCommand("market", "normal"); }, game_->state().mode != sim::Mode::Developer);
    button("旺盛市场", 283, 551, 112, 36, [this] { previewCommand("market", "high"); }, game_->state().mode != sim::Mode::Developer);
    const float rightX = 32 + (width_ - 54) / 2, rightW = (width_ - 54) / 2;
    const auto path = comparisonPath_.empty() ? slotPath(comparisonSlot_) : comparisonPath_;
    panel(rightX, 335, rightW, std::max(260, height_ - 383), "周报对照 · 当前 / " + filename(path));
    if (comparisonPath_.empty() && !validSlot(comparisonSlot_)) {
        renderer_->text("请输入有效的对照槽名。", rightX + 16, 379, 14, Warn);
        return;
    }
    static ComparisonHistory history;
    history.refresh(*game_, path);
    if (!history.error.empty()) {
        renderer_->text("无法读取对照存档 · " + history.error, rightX + 16, 379, 14, Warn, static_cast<int>(rightW - 32));
        return;
    }
    if (history.divergence.week) {
        const auto& row = history.divergence;
        renderer_->text("最近可比差异 W" + std::to_string(row.week) + " · " + differenceText(row),
                        rightX + 16, 379, 13, TealDark, static_cast<int>(rightW - 32));
    } else {
        renderer_->text(history.searchEnd ? "正在查找最近的周报差异…" : "两边都有记录的周次中未见差异。",
                        rightX + 16, 379, 13, Muted, static_cast<int>(rightW - 32));
    }
    float y = 421;
    const std::size_t first=static_cast<std::size_t>(history.page)*4;
    for (std::size_t i=first; i<history.recent.size() && i<first+4; ++i) {
        const auto& row=history.recent[history.recent.size()-1-i];
        renderer_->text("W" + std::to_string(row.week) + " 期末", rightX + 16, y, 13, Ink);
        renderer_->text(row.hasLeft ? formatMoney(row.left.close) : "无记录", rightX + 118, y, 13, row.hasLeft ? TealDark : Muted);
        renderer_->text(row.hasRight ? formatMoney(row.right.close) : "无记录", rightX + rightW / 2 + 20, y, 13, row.hasRight ? TealDark : Muted);
        renderer_->text("尾款 " + std::string(row.hasLeft ? formatMoney(row.left.receipts) : "无记录") + " | " + (row.hasRight ? formatMoney(row.right.receipts) : "无记录"), rightX + 16, y + 23, 11, Muted, static_cast<int>(rightW - 32));
        y += 52;
    }
    if (history.recent.empty()) renderer_->text("无近期结算记录", rightX + 16, y, 14, Muted);
    button("较新对照", rightX+16, 645, 114, 32, [] { --history.page; }, history.page==0);
    button("较早对照", rightX+139, 645, 114, 32, [] { ++history.page; }, history.recent.size()<=first+4);
}

} // namespace gui
