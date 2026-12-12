#include "game.hpp"

#include "sim.hpp"
#include "save.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace gui {
namespace {

std::string trim(const std::string& value) {
    std::size_t first = 0;
    while (first < value.size() && std::isspace(static_cast<unsigned char>(value[first]))) ++first;
    std::size_t last = value.size();
    while (last > first && std::isspace(static_cast<unsigned char>(value[last - 1]))) --last;
    return value.substr(first, last - first);
}

std::string defaultName(const group::State& state, int id) {
    const group::Company* company = group::find(state, id);
    if (!company) return "业务 #" + std::to_string(id);
    std::string title = "未知行业";
    try {
        title = sim::industryProfile(company->sector).name;
    } catch (const std::invalid_argument&) {
    }
    return std::string(id == 1 ? "总部" : "业务") + " #" + std::to_string(id) + " · " + title;
}

} // namespace

std::string slotPath(const std::string& slot) {
    return "gui-" + slot + ".sqlite3";
}

bool validSlot(const std::string& slot) {
    if (slot.empty() || slot.size() > 48) return false;
    return std::all_of(slot.begin(), slot.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '_' || c == '-';
    });
}

Game::Game(Options options) : options_(std::move(options)) {
    slot_ = options_.slot;
    savePath_ = options_.savePath.empty() ? slotPath(slot_) : options_.savePath;
    textScale = options_.textScale;
    loadPreferences();
    if (options_.textScale != 100) textScale = options_.textScale;
}

void Game::loadPreferences() {
    if(options_.preferencePath.size()<5 || options_.preferencePath.compare(options_.preferencePath.size()-4,4,".cfg")) return;
    std::ifstream input(options_.preferencePath.c_str(), std::ios::binary);
    std::string line;
    while (std::getline(input, line)) {
        const std::size_t split = line.find('=');
        if (split == std::string::npos) continue;
        const std::string key = trim(line.substr(0, split));
        const std::string value = trim(line.substr(split + 1));
        if (key == "view") view = value == "terminal" ? View::Terminal : View::Office;
        else if (key == "motion") motion = value != "0";
        else if (key == "labels") labels = value != "0";
        else if (key == "textScale") {
            const int scale = std::atoi(value.c_str());
            if (scale >= 100 && scale <= 200) textScale = std::min(150,scale);
        } else if (key.compare(0, 6, "alias.") == 0) {
            const int id = std::atoi(key.c_str() + 6);
            if (id > 0 && !value.empty()) legacyAliases_[id] = value;
        }
    }
}

void Game::savePreferences() {
    std::ostringstream output;
    output<<"view="<<(view==View::Terminal?"terminal":"office")<<"\n";
    output<<"textScale="<<textScale<<"\n";
    output<<"motion="<<motion<<"\n";
    output<<"labels="<<labels<<"\n";
    for(const auto& item:legacyAliases_) output<<"alias."<<item.first<<"="<<item.second<<"\n";
    std::string error;
    if(!storage::writePreferences(options_.preferencePath,output.str(),error)) notify(error,true);
}

bool Game::open(std::string& error) {
    if (!session_.open(savePath_, error)) {
        notify(error, true);
        return false;
    }
    pending_.reset();
    hasLastCommand_ = false;
    selectedCompany = 1;
    page = Page::Dashboard;
    selectedSector = state().companies.empty() ? "retail" : state().companies.front().sector;
    notify("已恢复 " + savePath_ + " · 第 " + std::to_string(state().week) + " 周");
    return true;
}

bool Game::create(const std::string& sector, std::string& error) {
    if (!session_.create(savePath_, sector, error)) {
        notify(error, true);
        return false;
    }
    pending_.reset();
    hasLastCommand_ = false;
    selectedCompany = 1;
    selectedSector = sector;
    page = Page::Dashboard;
    terms = group::Terms();
    orderKind = "standard";
    notify("已创建 " + companyName(1) + " · 只有手动结算会进入下一周");
    return true;
}

bool Game::reopen(std::string& error) {
    return open(error);
}

bool Game::forkTo(const std::string& branch, std::string& error) const {
    return validSlot(branch) && session_.forkTo(slotPath(branch), error);
}

bool Game::openBranch(const std::string& branch, std::string& error) {
    if (!validSlot(branch)) {
        error = "分支名只能使用英文字母、数字、下划线和连字符。";
        notify(error, true);
        return false;
    }
    const std::string nextPath = slotPath(branch);
    if (!session_.open(nextPath, error)) {
        notify(error, true);
        return false;
    }
    slot_ = branch;
    savePath_ = nextPath;
    options_.slot=slot_;
    options_.savePath=nextPath;
    selectedSector=state().companies.front().sector;
    resourceUnit=0;
    terms={};
    orderKind="standard";
    pending_.reset();
    hasLastCommand_ = false;
    selectedCompany = 1;
    page = Page::Dashboard;
    notify("已打开分支 " + branch + "，旧预览已失效");
    return true;
}

void Game::preview(const group::Command& command) {
    lastCommand_ = command;
    hasLastCommand_ = true;
    pending_.reset(new play::Preview(session_.preview(command)));
    previewRisk_=pending_->effects().endOfWeek.risk;
    if (pending_->effects().allowed) notify("已更新预览");
    else notify(pending_->effects().reason, true);
}

group::Command Game::order(const std::string& kind) const {
    group::Command command;
    command.verb = "order";
    command.arg = kind;
    command.company = selectedCompany;
    command.terms = terms;
    command.resourceUnit = resourceUnit;
    return command;
}

group::Quote Game::quoteOrder(const std::string& kind) const {
    return group::quote(state(),order(kind));
}

int Game::counterPrice(const std::string& kind) const {
    // Ask the same quote engine as a real order. A lower price can make the
    // advance insufficient, so only offer terms which are actually signable.
    auto cmd=order(kind);
    const int ceiling=group::quote(state(),cmd).maximumPrice;
    if(ceiling<60 || terms.price<=ceiling) return 0;
    cmd.terms.price=ceiling;
    return group::quote(state(),cmd).accepted?ceiling:0;
}

void Game::previewOrder(const std::string& kind) {
    orderKind = kind;
    preview(order(kind));
}

bool Game::requote(std::string& error) {
    if (!hasLastCommand_) {
        error = "没有可重新报价的操作。";
        notify(error, true);
        return false;
    }
    pending_.reset(new play::Preview(session_.preview(lastCommand_)));
    previewRisk_=pending_->effects().endOfWeek.risk;
    if (!pending_->effects().allowed) {
        error = pending_->effects().reason;
        notify(error, true);
        return false;
    }
    notify("已按当前第 " + std::to_string(state().week) + " 周重新报价，请再次确认");
    return true;
}

bool Game::commit(std::string& error) {
    if (!pending_) {
        error = "没有待确认的预览，经营数据未改变。";
        notify(error, true);
        return false;
    }
    if (!session_.commit(*pending_, error)) {
        notify(error + " 原进度保持不变，可重新报价。", true);
        return false;
    }
    pending_.reset();
    notify("已确认并保存 · 当前仍是第 " + std::to_string(state().week) + " 周");
    return true;
}

void Game::cancel() {
    pending_.reset();
    notify("已取消预览，未扣款、未推进周次");
}

bool Game::settle(std::string& error) {
    if (pending_) {
        error="请先确认或取消当前预览，再结算本周。";
        notify(error,true);
        return false;
    }
    const long long revision = state().revision;
    if (!session_.settleWeek(revision, error)) {
        notify(error + " 原进度保持不变。", true);
        return false;
    }
    pending_.reset();
    page = Page::Reports;
    notify("第 " + std::to_string(state().week - 1) + " 周已结算并保存；旧预览需重新报价");
    return true;
}

play::Desk Game::desk() const {
    return desk(selectedCompany);
}

play::Desk Game::desk(int id) const {
    return session_.query(id);
}

const group::Company* Game::company(int id) const {
    return group::find(state(), id);
}

std::string Game::companyName(int id) const {
    if(!id) return "历史来源未知";
    const auto* unit=company(id);
    if(unit && !unit->name.empty()) return unit->name;
    return defaultName(state(), id);
}

std::string Game::legacyAlias(int id) const {
    auto it=legacyAliases_.find(id);
    return it==legacyAliases_.end()?std::string():it->second;
}

bool Game::setCompanyName(int id,const std::string& name) {
    if (pending_) { notify("请先确认或取消当前方案，再编辑名称。",true); return false; }
    group::Command rename;
    rename.verb="rename"; rename.company=id; rename.arg=trim(name);
    if(company(id) && company(id)->name==rename.arg) { notify("名称未改变。"); return true; }
    std::string error;
    auto draft=session_.preview(rename);
    if(!session_.commit(draft,error)) { notify(error,true); return false; }
    notify("名称已保存到当前存档，合同仍按业务 #"+std::to_string(id)+" 追查。");
    return true;
}

void Game::setView(View next) {
    view = next;
    savePreferences();
}

void Game::setTextScale(int percent) {
    textScale = std::max(100, std::min(150, percent));
    savePreferences();
}

void Game::setMotion(bool on) {
    motion=on;
    savePreferences();
}

void Game::setLabels(bool on) {
    labels=on;
    savePreferences();
}

void Game::notify(const std::string& text, bool error) {
    ++notification_;
    message_ = text;
    messageError_ = error;
}

} // namespace gui
