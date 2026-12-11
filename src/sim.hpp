#ifndef SIMULATOR_SIM_HPP
#define SIMULATOR_SIM_HPP

#include <string>
#include <vector>

namespace sim {
enum class Mode { Challenge = 0, Sandbox = 1, Developer = 2 };
struct Sector { std::string id, name; };
struct Business { std::string sector; int level; int stake; };
struct Receipt { int due; long long amount; };
struct State {
    int week = 1;
    Mode mode = Mode::Challenge;
    long long cash = 120000;
    std::string home;
    std::vector<Business> businesses;
    long long debt = 0;
    std::vector<Receipt> receipts;
    bool ordered = false;
    int completed = 0;
    bool won = false;
    bool ended = false;
    int market = 0; // -1 = low, 0 = normal, 1 = high
};
const std::vector<Sector>& sectors();
State start(const std::string& id); // throws std::invalid_argument for unknown id
std::vector<std::string> desk(const State&);
std::string act(State&, const std::string& verb, const std::string& arg);
bool tryAct(State&, const std::string& verb, const std::string& arg, std::string& message);
std::string settle(State&);
bool challengeWon(const State&);
bool challengeEnded(const State&);
bool valid(const State&);
} // namespace sim
#endif
