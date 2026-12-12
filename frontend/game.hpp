#pragma once

#include "group_session.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace gui {

enum class View { Office, Terminal };
enum class Page { Industries, Dashboard, Orders, Manager, Group, Reports, Sandbox };

struct Options {
    std::string slot = "main";
    std::string start;
    std::string savePath;
    std::string preferencePath = "simulator_gui.cfg";
    std::string outputDirectory = "gui-acceptance";
    int width = 1280;
    int height = 720;
    int textScale = 100;
    int acceptanceLimit = 0;
    int quitAfterFrames = 0;
    int expectedWeek = 0;
    group::Money expectedCash = -1;
    bool acceptance = false;
    bool demo = false;
};

class Game {
public:
    explicit Game(Options options);

    bool open(std::string& error);
    bool create(const std::string& sector, std::string& error);
    bool reopen(std::string& error);
    bool forkTo(const std::string& branch, std::string& error) const;
    bool openBranch(const std::string& branch, std::string& error);

    void preview(const group::Command& command);
    void previewOrder(const std::string& kind);
    group::Quote quoteOrder(const std::string& kind) const;
    bool requote(std::string& error);
    bool commit(std::string& error);
    void cancel();
    bool settle(std::string& error);

    play::Desk desk() const;
    play::Desk desk(int company) const;
    const group::Company* company(int id) const;
    std::string companyName(int id) const;
    bool setCompanyName(int id, const std::string& name);
    std::string legacyAlias(int id) const;
    void setView(View view);
    void setTextScale(int percent);

    bool loaded() const { return session_.loaded(); }
    const play::Session& session() const { return session_; }
    play::Session& session() { return session_; }
    const group::State& state() const { return session_.query(); }
    const Options& options() const { return options_; }
    const std::string& savePath() const { return savePath_; }
    const std::string& slot() const { return slot_; }
    const std::shared_ptr<play::Preview>& pending() const { return pending_; }
    const group::Command& lastCommand() const { return lastCommand_; }
    bool hasLastCommand() const { return hasLastCommand_; }
    const std::string& message() const { return message_; }
    bool messageIsError() const { return messageError_; }
    void notify(const std::string& text, bool error = false);

    View view = View::Office;
    Page page = Page::Industries;
    int selectedCompany = 1;
    std::string selectedSector = "retail";
    std::string orderKind = "standard";
    group::Terms terms;
    int textScale = 100;

private:
    group::Command order(const std::string& kind) const;
    void loadPreferences();
    void savePreferences();

    Options options_;
    play::Session session_;
    std::string savePath_;
    std::string slot_;
    std::shared_ptr<play::Preview> pending_;
    group::Command lastCommand_;
    bool hasLastCommand_ = false;
    std::map<int, std::string> legacyAliases_; // v0.2.0 preferences did not identify a slot
    std::string message_;
    bool messageError_ = false;
};

std::string slotPath(const std::string& slot);
bool validSlot(const std::string& slot);

} // namespace gui
