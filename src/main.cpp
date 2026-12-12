#include "save.hpp"
#include "sim.hpp"

#include <algorithm>
#include <iostream>
#include <sstream>
#include <string>
#include <sys/stat.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace {
using std::string;
using sim::State;

// Native console output also works on systems whose default code page is not UTF-8.
// When stdout is redirected the transcript is always UTF-8.
void say(const string& s) {
#ifdef _WIN32
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode, written;
    if (GetConsoleMode(output, &mode) && !s.empty()) {
        int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
        if (n > 0) {
            std::wstring w(static_cast<size_t>(n), L' ');
            MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
            if (WriteConsoleW(output, w.data(), static_cast<DWORD>(n), &written, nullptr)) return;
        }
    }
#endif
    std::cout << s << std::flush;
}
bool readLine(const string& prompt, string& v) {
    say(prompt);
    if (!std::getline(std::cin, v)) return false;
    const auto begin = v.find_first_not_of(" \t\r\n");
    v = begin == string::npos ? string() : v.substr(begin, v.find_last_not_of(" \t\r\n") - begin + 1);
    return true;
}
bool slotOK(const string& s) {
    return !s.empty() && s.size() <= 32 && s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == string::npos;
}
string pathFor(const string& slot) { return "simulator-" + slot + ".sav"; }
bool exists(const string& path) {
#ifdef _WIN32
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
#else
    struct stat info;
    return stat(path.c_str(), &info) == 0;
#endif
}
void listSectors() {
    int i=0;
    for (const auto& s : sim::sectors()) say("  " + std::to_string(++i) + ". " + s.name + " (" + s.id + ")\n");
}
string sectorId(const string& input) {
    int i=0;
    for (const auto& s : sim::sectors()) {
        if (std::to_string(++i) == input || input == s.id) return s.id;
    }
    return {};
}
string sectorName(const string& id) {
    for (const auto& s : sim::sectors()) if (s.id == id) return s.name;
    return id;
}
void showDesk(const State& s) {
    const string mode = s.mode == sim::Mode::Challenge ? "限时挑战" : s.mode == sim::Mode::Sandbox ? "普通沙盒" : "开发沙盒";
    say("\n经理办公桌  |  " + sectorName(s.home) + "  |  " + mode + "  |  第 " + std::to_string(s.week) + " 周\n");
    for (const auto& line : sim::desk(s)) say(line + "\n");
}
void books(const State& s) {
    say("账上现金 " + std::to_string(s.cash) + " 元，贷款余额 " + std::to_string(s.debt) + " 元。\n");
    for (const auto& b : s.businesses) say("  " + sectorName(b.sector) + "  规模 " + std::to_string(b.level) + "  持股 " + std::to_string(b.stake) + "%\n");
    if (s.receipts.empty()) say("目前没有待收款项。\n");
    for (const auto& r : s.receipts) say("  第 " + std::to_string(r.due) + " 周到期应收 " + std::to_string(r.amount) + " 元\n");
}
void help() {
    say("1 普通单   2 加急单   3 结算本周   4 自建或扩张   5 收购   6 投资   7 查账\n"
        "desk 回到办公桌   sectors 行业列表   quote 行业 比较进入成本   next 预测周末现金\n"
        "focus 行业 切换主营   borrow 金额 借款   repay 金额 还款\n"
        "sandbox 通关后转普通沙盒   developer 通关后转开发沙盒\n"
        "grant 金额 调整实验资金   market low/normal/high 改变实验市场\n"
        "fork 槽名 复制实验起点并切换   new 槽名 另开新局   quit 保存退出\n"
        "行动先预览，输入 y 才执行。只有 3 或 settle 会推进时间。\n");
}
bool writeState(const State& s, const string& path, const State* expected = nullptr) {
    string err;
    if (expected ? storage::saveIfCurrent(s, *expected, path, err) : storage::create(s, path, err)) return true;
    say("无法保存到 " + path + "。本次更改未生效。" + err + "\n");
    return false;
}
enum class Creation { Ready, Cancelled, Failed };
Creation createGame(State& s, const string& path) {
    say("\n选择主营行业。起步后仍可跨行业经营。\n");
    listSectors();
    string choice;
    while (readLine("行业编号或代号（info 编号 预览，q 返回）> ", choice) && choice != "q") {
        if (choice.compare(0, 5, "info ") == 0) {
            const string preview = sectorId(choice.substr(5));
            if (!preview.empty()) showDesk(sim::start(preview));
            else say("没有这个行业。\n");
            continue;
        }
        string id = sectorId(choice);
        if (id.empty()) { say("请从列表中选择。\n"); continue; }
        State fresh = sim::start(id);
        if (!writeState(fresh, path)) return Creation::Failed;
        s = fresh;
        return Creation::Ready;
    }
    return Creation::Cancelled;
}
int run(string slot) {
    string path = pathFor(slot), err;
    State s;
    say("企业经营模拟  |  本地文字原型\n当前存档位于工作目录下的 " + path + "\n");
    if (exists(path)) {
        if (!storage::load(s, path, err)) { say("读档失败，原文件已保留。" + err + "\n可用 --slot 新名称另开存档。\n"); return 1; }
        say("已恢复上次经营进度。\n");
    } else {
        const auto created = createGame(s, path);
        if (created != Creation::Ready) return created == Creation::Cancelled ? 0 : 1;
    }
    showDesk(s);
    help();
    string line;
    while (readLine("\n办公桌（? 查看操作）> ", line)) {
        std::istringstream in(line);
        string verb, arg, extra;
        in >> verb >> arg;
        if (in >> extra) { say("参数过多。输入 ? 查看操作。\n"); continue; }
        if (verb.empty()) continue;
        if (verb == "quit" || verb == "q") break;
        if (verb == "?" || verb == "help") { help(); continue; }
        if (verb == "desk") { showDesk(s); continue; }
        if (verb == "sectors") { listSectors(); continue; }
        if (verb == "next" || verb == "quote") {
            string result;
            sim::tryAct(s, verb, verb == "quote" ? sectorId(arg) : arg, result);
            say(result + "\n"); continue;
        }
        if (verb == "7" || verb == "books") { books(s); continue; }
        if (verb == "new" || verb == "fork") {
            if (!slotOK(arg)) { say("请输入 1–32 位字母、数字、连字符或下划线作为新槽名。\n"); continue; }
            string dest = pathFor(arg);
            if (exists(dest)) { say("这个槽已存在，原档保留。请另选名称。\n"); continue; }
            if (verb == "new" ? createGame(s, dest) != Creation::Ready : !writeState(s, dest)) continue;
            path = dest;
            say("已切换存档到 " + path + "。\n");
            showDesk(s); continue;
        }
        if (verb == "3" || verb == "settle") {
            if (!arg.empty()) { say("结算不接受额外参数。\n"); continue; }
            State next = s;
            string report = sim::settle(next);
            if (next.week == s.week) { say(report + "\n"); continue; }
            if (writeState(next, path, &s)) { s = next; say("\n" + report + "\n"); showDesk(s); }
            continue;
        }
        if (verb == "1") { verb = "order"; arg = "standard"; }
        if (verb == "2") { verb = "order"; arg = "rush"; }
        if (verb == "4") verb = "expand";
        if (verb == "5") verb = "acquire";
        if (verb == "6") verb = "invest";
        if (verb == "expand" || verb == "acquire" || verb == "invest" || verb == "focus") {
            if (arg.empty()) { listSectors(); if (!readLine("选择目标行业（q 取消）> ", arg)) break; }
            if (arg=="q") continue;
            arg = sectorId(arg);
            if (arg.empty()) { say("没有这个行业。\n"); continue; }
        }
        if (verb != "order" && verb != "expand" && verb != "acquire" && verb != "invest" && verb != "focus" &&
            verb != "borrow" && verb != "repay" && verb != "sandbox" && verb != "developer" &&
            verb != "grant" && verb != "market") { say("没有这个操作。输入 ? 查看操作。\n"); continue; }
        State candidate = s;
        string result;
        if (!sim::tryAct(candidate, verb, arg, result)) { say(result + "\n"); continue; }
        say("\n方案预览\n" + result + "\n现金 " + std::to_string(s.cash) + " → " + std::to_string(candidate.cash) + " 元。\n");
        if (!candidate.ended) say(sim::act(candidate, "next", "") + "\n");
        string confirm;
        if (!readLine("确认执行？[y/N] ", confirm)) break;
        if (confirm != "y" && confirm != "Y") { say("已取消。\n"); continue; }
        if (writeState(candidate, path, &s)) { s = candidate; say("已执行并保存。\n"); showDesk(s); }
    }
    say("\n进度保存在 " + path + "。\n");
    return 0;
}
}
int main(int argc, char** argv) {
    if (argc==1) return run("main");
    if (argc==3 && string(argv[1])=="--slot" && slotOK(argv[2])) return run(argv[2]);
    say("用法：simulator [--slot NAME]\n存档放在当前工作目录。NAME 可用字母、数字、连字符和下划线。\n");
    return argc==2 && string(argv[1])=="--help" ? 0 : 2;
}
