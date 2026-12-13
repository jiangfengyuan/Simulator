#pragma once

#include "group_session.hpp"
#include "graphics/preferences.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace gui {

enum class View { Office, Terminal };
enum class Page { Industries, Dashboard, Orders, Manager, Group, Reports, Sandbox, Finance };

struct Options {
    std::string slot = "main";
    std::string start;
    std::string savePath;
    std::string dataDirectory;
    std::string preferencePath;
    std::string outputDirectory;
    std::string importPath;
    bool explicitSlot = false;
    bool rememberSlot = false;
    bool explicitScale = false;
    int width = 1280;
    int height = 720;
    int textScale = 100;
    int acceptanceLimit = 0;
    int quitAfterFrames = 0;
    int expectedWeek = 0;
    group::Money expectedCash = 0;
    bool checkCash = false;
    int benchmarkSeconds = 0;
    bool compatibility = false;
    bool graphicsCheck = false, calibrate = false, qualityMatrix = false;
    bool graphicsSmoke = false, warp = false;
    int studyFrames = 0,studyRuns = 0;
    std::string studyProfile;
    bool acceptance = false;
    bool direct = false;
};

bool parseOptions(int argc, const char* const* argv, Options& options, std::string& error);
bool parseInteger(const std::string& value, long long& number);

class Game {
public:
    explicit Game(Options options);

    bool open(std::string& error);
    bool create(const std::string& sector, std::string& error, const std::string& name = {});
    bool reopen(std::string& error);
    bool forkTo(const std::string& branch, std::string& error) const;
    bool openBranch(const std::string& branch, std::string& error);
    bool importTo(const std::string& source, const std::string& slot, std::string& error);
    std::string branchPath(const std::string& slot) const;
    const std::string& directory() const { return directory_; }
    bool hasLastSlot() const { return !lastSlot_.empty(); }

    void preview(const group::Command& command);
    void previewOrder(const std::string& kind);
    group::Quote quoteOrder(const std::string& kind) const;
    int counterPrice(const std::string& kind) const;
    bool requote(std::string& error);
    bool commit(std::string& error);
    void cancel();
    bool settle(std::string& error);
    play::CashRisk cashRisk() const {return desk().thisWeek.risk;}
    play::CashRisk previewRisk() const {return pending_ ? pending_->effects().endOfWeek.risk : play::CashRisk{};}

    play::Desk desk() const;
    play::Desk desk(int company) const;
    const group::Company* company(int id) const;
    std::string companyName(int id) const;
    bool setCompanyName(int id, const std::string& name);
    std::string legacyAlias(int id) const;
    void setView(View view);
    void setTextScale(int percent);
    void setMotion(bool on);
    void setLabels(bool on);
    gfx::Preferences graphics;
    void storeDisplay() { savePreferences(); }
    bool motion = true;
    bool labels = true;
    int resourceUnit = 0;
    unsigned long long notification() const { return notification_; }

    bool loaded() const { return session_.loaded(); }
    const play::Session& session() const { return session_; }
    const group::State& state() const { return session_.query(); }
    const Options& options() const { return options_; }
    const std::string& savePath() const { return savePath_; }
    const std::string& slot() const { return slot_; }
    const std::shared_ptr<play::Preview>& pending() const { return pending_; }
    bool hasLastCommand() const { return hasLastCommand_; }
    const std::string& message() const { return message_; }
    bool messageIsError() const { return messageError_; }
    void notify(const std::string& text, bool error = false);

    View view = View::Office;
    Page page = Page::Industries;
    int selectedCompany = 1;
    std::string selectedSector = "retail";
    group::Terms terms;
    int textScale = 100;

private:
    group::Command order(const std::string& kind) const;
    void loadPreferences();
    void savePreferences();
    void opened();

    Options options_;
    play::Session session_;
    std::string savePath_;
    std::string directory_;
    std::string lastSlot_;
    std::string slot_;
    std::shared_ptr<play::Preview> pending_;
    group::Command lastCommand_;
    bool hasLastCommand_ = false;
    std::map<int, std::string> legacyAliases_; // v0.2.0 preferences did not identify a slot
    std::string message_;
    bool messageError_ = false;
    unsigned long long notification_ = 0;
};

std::string slotPath(const std::string& slot);
std::string joinPath(const std::string& directory, const std::string& name);
std::string fileName(const std::string& path);
std::string guiSlot(const std::string& name);
bool validSlot(const std::string& slot);

} // namespace gui
