#include "game.hpp"

#include "sim.hpp"
#include "save.hpp"
#include "group_store.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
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

std::string joinPath(const std::string& directory, const std::string& name) {
    if(directory.empty()) return name;
    return directory + (directory.back()=='/' || directory.back()=='\\' ? "" : "/") + name;
}

std::string fileName(const std::string& path) {
    return path.substr(path.find_last_of("/\\") + 1);
}

std::string guiSlot(const std::string& name) {
    if(name.size()<=12 || name.compare(0,4,"gui-") || name.compare(name.size()-8,8,".sqlite3")) return {};
    const auto slot=name.substr(4,name.size()-12);
    return validSlot(slot) ? slot : std::string{};
}

std::string slotPath(const std::string& slot) {
    return "gui-" + slot + ".sqlite3";
}

bool validSlot(const std::string& slot) {
    if (slot.empty() || slot.size() > 48) return false;
    return slot.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos;
}

std::string Game::branchPath(const std::string& slot) const {
    return validSlot(slot) ? joinPath(directory_,slotPath(slot)) : std::string{};
}

Game::Game(Options options) : options_(std::move(options)) {
    if(options_.preferencePath.empty()) options_.preferencePath=joinPath(options_.dataDirectory,"simulator_gui.cfg");
    directory_ = options_.savePath.empty() ? options_.dataDirectory :
        options_.savePath.substr(0,options_.savePath.find_last_of("/\\")+1);
    textScale = options_.textScale;
    loadPreferences();
    const bool resumeLast = options_.rememberSlot && !options_.explicitSlot && options_.start.empty()
                            && options_.savePath.empty() && !lastSlot_.empty();
    slot_ = resumeLast ? lastSlot_ : options_.slot;
    savePath_ = options_.savePath.empty() ? branchPath(slot_) : options_.savePath;
    if (options_.explicitScale || options_.textScale != 100) textScale = options_.textScale;
}

void Game::loadPreferences() {
    std::string settings, error;
    if(!storage::readPreferences(options_.preferencePath,settings,error)) {
        if(!error.empty()) notify(error,true);
        return;
    }
    std::istringstream input(settings);
    bool hasCustom=false;
    std::string line;
    while (std::getline(input, line)) {
        const std::size_t split = line.find('=');
        if (split == std::string::npos) continue;
        const std::string key = trim(line.substr(0, split));
        const std::string value = trim(line.substr(split + 1));
        if (key == "view") view = value == "terminal" ? View::Terminal : View::Office;
        else if (key == "motion") motion = value != "0";
        else if (key == "labels") labels = value != "0";
        else if (key == "lastSlot" && validSlot(value)) lastSlot_=value;
        else if (key == "textScale") {
            long long scale;
            if (parseInteger(value,scale) && scale >= 100 && scale <= 200 && scale%25==0)
                textScale = int(scale);
        } else if(key.compare(0,4,"gfx.")==0) {
            if(key=="gfx.custom") hasCustom=true;
            long long n;
            if(parseInteger(value,n))
                graphics.fields([&](const char* k,int& field,int lo,int hi) {
                    if(key.substr(4)==k && n>=lo && n<=hi) field=int(n);
                });
        } else if (key.compare(0, 6, "alias.") == 0) {
            long long id;
            if (parseInteger(key.substr(6),id) && id > 0 && id <= INT_MAX &&
                !value.empty() && group::validCompanyName(value))
                legacyAliases_[static_cast<int>(id)] = value;
        }
    }
    // Preserve manually chosen pre-template settings on migration.
    if(!hasCustom && (graphics.detail!=5 || graphics.shadow!=5 || graphics.reflections!=2 ||
        graphics.activity!=3 || graphics.light || graphics.filter || !graphics.neural)) graphics.custom=1;
}

void Game::savePreferences() {
    std::ostringstream output;
    output<<"view="<<(view==View::Terminal?"terminal":"office")<<"\n";
    output<<"textScale="<<textScale<<"\n";
    output<<"motion="<<motion<<"\n";
    output<<"labels="<<labels<<"\n";
    graphics.fields([&](const char* k,int value,int,int){ output<<"gfx."<<k<<"="<<value<<"\n"; });
    if(!lastSlot_.empty()) output<<"lastSlot="<<lastSlot_<<"\n";
    for(const auto& item:legacyAliases_) output<<"alias."<<item.first<<"="<<item.second<<"\n";
    std::string error;
    if(!storage::writePreferences(options_.preferencePath,output.str(),error)) notify(error,true);
}

bool Game::open(std::string& error) {
    if (!session_.open(savePath_, error)) {
        notify(error, true);
        return false;
    }
    notify("已恢复 " + fileName(savePath_) + " · 第 " + std::to_string(state().week) + " 周");
    opened();
    return true;
}

bool Game::create(const std::string& sector, std::string& error, const std::string& name) {
    if (!session_.create(savePath_, sector, error, trim(name))) {
        notify(error, true);
        return false;
    }
    notify("已创建 " + companyName(1) + " · 只有手动结算会进入下一周");
    opened();
    return true;
}

void Game::opened() {
    pending_.reset();
    hasLastCommand_ = false;
    selectedCompany = 1;
    selectedSector = company(1)->sector;
    page = Page::Dashboard;
    resourceUnit=0;
    terms = group::Terms();
    if(options_.rememberSlot && validSlot(slot_) && lastSlot_!=slot_) {
        lastSlot_=slot_;
        savePreferences();
    }
}

bool Game::reopen(std::string& error) {
    return open(error);
}

bool Game::forkTo(const std::string& branch, std::string& error) const {
    if(!validSlot(branch)) { error="分支槽名无效。"; return false; }
    return session_.forkTo(branchPath(branch), error);
}

bool Game::openBranch(const std::string& branch, std::string& error) {
    if (!validSlot(branch)) {
        error = "分支名只能使用英文字母、数字、下划线和连字符。";
        notify(error, true);
        return false;
    }
    const std::string nextPath = branchPath(branch);
    if (!session_.open(nextPath, error)) {
        notify(error, true);
        return false;
    }
    slot_ = branch;
    savePath_ = nextPath;
    options_.slot=slot_;
    options_.savePath=nextPath;
    notify("已打开分支 " + branch + "，旧预览已失效");
    opened();
    return true;
}

bool Game::importTo(const std::string& source,const std::string& slot,std::string& error) {
    if(!validSlot(slot) || source.empty() || pending_) {
        error="请先处理预览，并选择文件和新的有效槽名。";
        return false;
    }
    auto extension=source.substr(source.find_last_of('.')+1);
    for(char& c:extension) if(c>='A' && c<='Z') c+=('a'-'A');
    const auto destination=branchPath(slot);
    const bool copied=extension=="sav" ? groupstore::importLegacy(source,destination,error)
                                        : groupstore::importSnapshot(source,destination,error);
    if(!copied || !openBranch(slot,error)) return false;
    if(!messageError_) notify("已导入新槽 " + slot + "，源文件保留。");
    return true;
}

void Game::preview(const group::Command& command) {
    lastCommand_ = command;
    hasLastCommand_ = true;
    pending_.reset(new play::Preview(session_.preview(command)));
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
    preview(order(kind));
}

bool Game::requote(std::string& error) {
    if (!hasLastCommand_) {
        error = "没有可重新报价的操作。";
        notify(error, true);
        return false;
    }
    pending_.reset(new play::Preview(session_.preview(lastCommand_)));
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
        notify(error + " 本次预览已保留。", true);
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
    textScale = std::max(100, std::min(200, percent));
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
