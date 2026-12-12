#include "app.hpp"

#include "sqlite3.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace gui {

void App::accept(bool condition, const std::string& description) {
    if (!condition) throw std::runtime_error("验收失败：" + description);
    acceptanceReport_ += "[通过] " + description + "\n";
    std::cout << "[PASS] " << description << "\n";
}

void App::screenshotStep(const std::string& name) {
    capture(name);
    acceptanceReport_ += "[截图] " + options_.outputDirectory + "/" + name + ".bmp\n";
}

void App::buildAcceptance() {
    acceptanceSteps_.push_back([this] {
        accept(game_->loaded() && game_->state().week == 1 && game_->desk().cash == 120000, "零售真实开局现金 120,000 元");
        game_->setView(View::Office);
        game_->previewOrder("standard");
        accept(game_->pending() && game_->pending()->effects().allowed, "办公室普通单预览由内核允许");
        screenshotStep("office-preview");
    });
    acceptanceSteps_.push_back([this] {
        injectKey(SDL_SCANCODE_F2);
    });
    acceptanceSteps_.push_back([this] {
        accept(game_->view == View::Terminal && game_->pending() && game_->pending()->command().terms.units == game_->terms.units, "键盘切到终端后保留公司、条款与同一预览");
        accept(game_->pending()->effects().after == 112400 && game_->pending()->effects().endOfWeek.report.close == 125080, "零售预览签后 112,400 元、预计期末 125,080 元");
        screenshotStep("terminal-preview");
        injectKey(SDL_SCANCODE_C, SDL_KMOD_ALT);
    });
    acceptanceSteps_.push_back([this] {
        accept(!game_->pending() && game_->desk().cash == 112400 && game_->state().week == 1, "终端键盘确认后签单现金 112,400 元且不推进周次");
        std::string error;
        accept(!game_->commit(error) && game_->desk().cash == 112400 && game_->state().contracts.size() == 1, "重复确认被拒绝且不会重复扣款");
        dialog_ = Dialog::Settle;
        screenshotStep("settle-confirmation");
    });
    acceptanceSteps_.push_back([this] {
        std::string error;
        accept(game_->settle(error), "玩家明确选择后手动结算成功");
        dialog_ = Dialog::None;
        accept(game_->state().week == 2 && game_->state().reports.back().close == 125080 && game_->state().reports.back().receipts == 15080, "零售第一周收款 15,080 元、期末 125,080 元");
        screenshotStep("weekly-report");
    });
    acceptanceSteps_.push_back([this] {
        std::string error;
        accept(game_->reopen(error) && game_->state().week == 2 && game_->desk().cash == 125080, "退出式重开后恢复周次与现金");
        game_->previewOrder("standard");
        injectKey(SDL_SCANCODE_F1);
    });
    acceptanceSteps_.push_back([this] {
        const auto cash = game_->desk().cash;
        const auto revision = game_->state().revision;
        game_->cancel();
        accept(game_->view == View::Office && !game_->pending() && game_->desk().cash == cash && game_->state().revision == revision, "跨视图取消不扣款、不改变修订号");
        screenshotStep("office-cancel");
    });
    acceptanceSteps_.push_back([this] {
        group::Command policy;
        policy.verb = "policy";
        policy.company = 1;
        policy.policy.resources = true;
        policy.policy.orders = false;
        policy.policy.finance = false;
        policy.policy.approval = false;
        policy.policy.limit = 10000;
        policy.policy.reserve = 20000;
        game_->selectedCompany = 1;
        game_->preview(policy);
        std::string error;
        accept(game_->commit(error), "只授权零售补货并保存");
        game_->page = Page::Manager;
        screenshotStep("manager-proposals");
    });
    acceptanceSteps_.push_back([this] {
        previewCommand("approve");
        std::string error;
        accept(game_->commit(error), "批准本周补货提案");
        accept(game_->settle(error), "经理在手动结算时执行补货");
        dialog_ = Dialog::None;
        game_->page = Page::Manager;
        std::vector<group::Audit> audit;
        accept(game_->session().auditPage(0, 1000, audit, error) && !audit.empty(), "经理日志可从结构化审计接口读取");
        screenshotStep("manager-log");
    });
    acceptanceSteps_.push_back([this] {
        group::Command expand;
        expand.verb = "expand";
        expand.arg = "software";
        expand.company = 1;
        game_->selectedCompany = 1;
        game_->preview(expand);
        std::string error;
        accept(game_->commit(error), "真实自建软件子公司");
        game_->selectedCompany = 2;
        game_->page = Page::Group;
        previewCommand("merge");
        accept(game_->pending() && game_->pending()->effects().handover.from == 2, "并入预览包含承接公司、现金、债务、合同和产能");
        screenshotStep("org-change-preview");
    });
    acceptanceSteps_.push_back([this] {
        game_->cancel();
        game_->selectedCompany = 1;
        game_->previewOrder("standard");
        const auto revision = game_->state().revision;
        const auto cash = game_->desk().cash;
        sqlite3* database = nullptr;
        accept(sqlite3_open(game_->savePath().c_str(), &database) == SQLITE_OK, "打开验收存档以制造真实写锁");
        accept(sqlite3_exec(database, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK, "取得 SQLite 独占写锁");
        std::string error;
        const bool committed = game_->commit(error);
        accept(!committed && game_->state().revision == revision && game_->desk().cash == cash && game_->pending(), "锁库保存失败保留原进度、现金和待确认预览");
        sqlite3_exec(database, "ROLLBACK", nullptr, nullptr, nullptr);
        sqlite3_close(database);
        screenshotStep("save-failure");
    });
    acceptanceSteps_.push_back([this] {
        game_->cancel();
        game_->setView(View::Terminal);
        game_->page = Page::Dashboard;
        resize(900, 600);
        screenshotStep("terminal-narrow-900x600");
    });
    acceptanceSteps_.push_back([this] {
        game_->setTextScale(150);
        renderer_->setTextScale(150);
        activateInput(Input::Alias,"岚岫城市生活服务与跨境供应链控股集团有限公司总部");
        screenshotStep("company-rename");
        injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this] {
        std::string error;
        accept(game_->reopen(error) && game_->companyName(1)=="岚岫城市生活服务与跨境供应链控股集团有限公司总部",
               "中文名称写入 SQLite，重新打开后仍使用该名称");
        screenshotStep("long-company-name-150-percent");
    });
    acceptanceSteps_.push_back([this] {
        game_->setTextScale(100);
        renderer_->setTextScale(100);
        game_->setCompanyName(1, "");
        resize(1280, 720);
        injectKey(SDL_SCANCODE_S, SDL_KMOD_ALT);
    });
    acceptanceSteps_.push_back([this] {
        injectKey(SDL_SCANCODE_F2);
    });
    acceptanceSteps_.push_back([this] {
        injectKey(SDL_SCANCODE_C, SDL_KMOD_ALT);
    });
    acceptanceSteps_.push_back([this] {
        accept(!game_->pending() && game_->state().companies.front().ordered, "纯键盘普通单预览、视图切换与确认完成");
        screenshotStep("keyboard-flow");
        injectKey(SDL_SCANCODE_F9);
    });
    acceptanceSteps_.push_back([this] {
        accept(dialog_==Dialog::Settle && game_->state().week==3,"F9 只打开结算确认，时间保持不变");
        injectKey(SDL_SCANCODE_TAB);
    });
    acceptanceSteps_.push_back([this] {
        accept(focus_==0 && hotspots_[0].label=="返回经营","键盘焦点在重绘之后仍可用");
        injectKey(SDL_SCANCODE_TAB);
    });
    acceptanceSteps_.push_back([this] {
        accept(focus_==1 && hotspots_[1].label=="结算本周","第二次 Tab 到达结算按钮");
        injectKey(SDL_SCANCODE_RETURN);
    });
    acceptanceSteps_.push_back([this] {
        accept(dialog_==Dialog::None && game_->state().week==4,"Enter 确认只结算一周");
    });
    acceptanceSteps_.push_back([this] {
        Options factory = options_;
        factory.start = "manufacturing";
        const auto tag = std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
        factory.savePath = options_.outputDirectory + "/manufacturing-" + tag + ".sqlite3";
        manufacturingPath_ = factory.savePath;
        replaceGame(factory);
        std::string error;
        accept(game_->create("manufacturing", error) && game_->desk().cash == 120000, "制造真实开局现金 120,000 元");
        game_->terms.units = 10;
        game_->previewOrder("standard");
        accept(game_->pending() && !game_->pending()->effects().allowed && game_->pending()->effects().cashShortfall > 0, "资金不足显示真实缺额且预览不可确认");
        screenshotStep("insufficient-funds");
    });
    acceptanceSteps_.push_back([this] {
        game_->terms = group::Terms();
        game_->previewOrder("standard");
        accept(game_->pending()->effects().after == 105000 && game_->pending()->effects().endOfWeek.report.close == 100700, "制造预览签后 105,000 元、第一周期末 100,700 元");
        std::string error;
        accept(game_->commit(error) && game_->desk().cash == 105000, "制造签单现金 105,000 元");
        accept(game_->settle(error) && game_->state().reports.back().close == 100700 && game_->state().reports.back().receipts == 0, "制造第一周没有提前收到尾款");
        dialog_ = Dialog::None;
    });
    acceptanceSteps_.push_back([this] {
        std::string error;
        accept(game_->settle(error) && game_->state().reports.back().receipts == 0, "制造第二周仍无尾款");
        accept(game_->settle(error) && game_->state().reports.back().receipts == 25608, "制造第三周末尾款 25,608 元到账一次");
        dialog_ = Dialog::None;
        game_->page = Page::Reports;
        screenshotStep("manufacturing-week3-report");
    });
    acceptanceSteps_.push_back([this] {
        const std::string branch = "factory-branch-" + std::to_string(std::chrono::high_resolution_clock::now().time_since_epoch().count());
        std::string error;
        comparisonPath_ = options_.outputDirectory + "/" + branch + ".sqlite3";
        accept(game_->session().forkTo(comparisonPath_, error), "从同一周创建隔离的沙盒对照分支");
        comparisonSlot_ = branch;
        game_->page = Page::Sandbox;
        screenshotStep("sandbox-comparison");
    });
    acceptanceSteps_.push_back([this] {
        Options startup = options_;
        startup.start.clear();
        startup.savePath = options_.outputDirectory + "/startup-no-save.sqlite3";
        replaceGame(startup);
        compared_ = {2, 7, 11};
        game_->selectedSector = "manufacturing";
        accept(!game_->loaded() && sim::sectors().size() == 22, "开局页列出全部 22 个真实行业");
        screenshotStep("industry-comparison");
    });
    acceptanceSteps_.push_back([this] {
        acceptanceReport_ += "渲染后端：" + backend_ + "\n零售与制造均使用 play::Session 真实存档。\n";
        std::ofstream report(options_.outputDirectory + "/acceptance.txt", std::ios::binary | std::ios::trunc);
        report << acceptanceReport_;
        acceptanceDone_ = true;
    });
}

void App::runAcceptanceStep() {
    if (options_.acceptanceLimit > 0 && acceptanceStep_ >= options_.acceptanceLimit) {
        std::ofstream report(options_.outputDirectory + "/acceptance-partial.txt", std::ios::binary | std::ios::trunc);
        report << acceptanceReport_;
        acceptanceDone_ = true;
        return;
    }
    if (acceptanceStep_ >= static_cast<int>(acceptanceSteps_.size())) {
        acceptanceDone_ = true;
        return;
    }
    acceptanceSteps_[static_cast<std::size_t>(acceptanceStep_++)]();
}

} // namespace gui
