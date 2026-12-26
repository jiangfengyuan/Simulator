#ifdef NDEBUG
#undef NDEBUG
#endif
#include "save.hpp"

#include <cassert>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <string>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
bool same(const sim::State& a, const sim::State& b) {
    if (a.week != b.week || a.mode != b.mode || a.cash != b.cash || a.home != b.home ||
        a.debt != b.debt || a.ordered != b.ordered || a.completed != b.completed ||
        a.won != b.won || a.ended != b.ended || a.market != b.market ||
        a.businesses.size() != b.businesses.size() || a.receipts.size() != b.receipts.size()) return false;
    for (std::size_t i = 0; i < a.businesses.size(); ++i)
        if (a.businesses[i].sector != b.businesses[i].sector ||
            a.businesses[i].level != b.businesses[i].level || a.businesses[i].stake != b.businesses[i].stake)
            return false;
    for (std::size_t i = 0; i < a.receipts.size(); ++i)
        if (a.receipts[i].due != b.receipts[i].due || a.receipts[i].amount != b.receipts[i].amount)
            return false;
    return true;
}

std::string makeDir() {
#ifdef _WIN32
    int pid = _getpid();
#else
    int pid = getpid();
#endif
    for (unsigned i = 0; i < 100; ++i) {
        std::string dir = "save-test-" + std::to_string(pid) + "-" + std::to_string(i);
#ifdef _WIN32
        int rc = _mkdir(dir.c_str());
#else
        int rc = mkdir(dir.c_str(), 0700);
#endif
        if (!rc) return dir;
        assert(errno == EEXIST);
    }
    return {};
}
std::string readBytes(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    assert(f);
    return std::string(std::istreambuf_iterator<char>(f), {});
}
void writeBytes(const std::string& p, const std::string& s) {
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f.write(s.data(), static_cast<std::streamsize>(s.size()));
    f.close();
    assert(f);
}
// Make a well-checksummed malformed input to exercise validation past CRC.
std::string fixture(const std::string& body) {
    std::uint32_t crc = ~0u;
    for (unsigned char b : body) {
        crc ^= b;
        for (int i = 0; i < 8; ++i)
            crc = (crc & 1 ? 0xedb88320U : 0U) ^ (crc >> 1);
    }
    std::ostringstream out;
    out << "SIMULATOR 1\n" << std::hex << std::setw(8) << std::setfill('0') << ~crc << '\n' << body;
    return out.str();
}
}

int main() {
    const auto dir = makeDir();
    assert(!dir.empty());
    const auto file = dir + "/game.sav";
    const auto unicode = dir + u8"/我的企业.sav";
    std::string err;
    const auto& sectors = sim::sectors();
    assert(sectors.size() > 1);
    sim::State orig = sim::start(sectors[0].id), read = sim::start(sectors[1].id);
    const sim::State initial = orig;
    // A mid-week save should preserve the signed order, debt, and minority stake.
    std::string msg;
    assert(sim::tryAct(orig, "borrow", "10000", msg));
    assert(sim::tryAct(orig, "invest", sectors[1].id, msg));
    assert(sim::tryAct(orig, "order", "standard", msg));
    assert(storage::create(orig, file, err) && err.empty());
    const auto created = readBytes(file);
    assert(!storage::create(initial, file, err) && !err.empty());
    assert(readBytes(file) == created);
    assert(storage::load(read, file, err) && err.empty() && same(orig, read));
    assert(sim::settle(read) == sim::settle(orig) && same(orig, read));
    assert(storage::save(orig, file, err));
    assert(storage::load(read, file, err) && same(orig, read));
    const auto saved = readBytes(file);

    // Invalid state cannot clobber the latest good disk save.
    auto invalid = orig;
    invalid.week = -1;
    assert(!storage::save(invalid, file, err) && !err.empty());
    assert(readBytes(file) == saved);
    assert(!storage::save(orig, dir, err));

    // Ended and post-challenge flags, mode and custom market survive a round trip.
    auto late = initial;
    late.week = 1000;
    late.completed = 100;
    late.won = true;
    late.mode = sim::Mode::Developer;
    late.market = -1;
    assert(storage::create(late, unicode, err));
    assert(!storage::create(initial, unicode, err) && !err.empty());
    assert(storage::load(read, unicode, err) && same(late, read));
    late.mode = sim::Mode::Sandbox;
    late.market = 0;
    assert(storage::save(late, unicode, err));
    assert(storage::load(read, unicode, err) && same(late, read));
    auto ended = initial;
    ended.week = 2;
    ended.cash = -100;
    ended.ended = true;
    assert(storage::save(ended, unicode, err));
    assert(storage::load(read, unicode, err) && same(ended, read));
    assert(!storage::load(read, dir + "/missing.sav", err) && same(ended, read));

    auto reject = [&](const std::string& bytes) {
        writeBytes(file, bytes);
        assert(!storage::load(read, file, err));
        assert(!err.empty() && same(read, ended));
    };
    reject(saved.substr(0, saved.size() / 2));
    reject("SIMULATOR 999\n");
    reject(std::string(129 * 1024, 'x'));
    std::string damaged = saved;
    damaged.back() ^= 1;
    reject(damaged);
    const auto bodyAt = saved.find('\n', saved.find('\n') + 1) + 1;
    const auto body = saved.substr(bodyAt);
    reject(fixture(body + "unexpected\n"));
    reject(fixture("state 999999999999999999999 0 0 unknown 0 0 0 0 0 0\n"));
    reject(fixture(body.substr(0,body.find("businesses ")) + "businesses 2147483647\n"));
    reject(fixture(body.substr(0,body.find("receipts ")) + "receipts -1\n"));
    reject(fixture("state 1 0 20 unknown 0 0 0 0 0 0\nbusinesses 1\nunknown 1 100\nreceipts 0\n"));
    assert(!storage::save(initial, std::string("ab\0cd", 5), err));
    const auto config = dir + u8"/中文偏好.cfg";
    const std::string settings = "view=office\ntextScale=150\nmotion=0\nlabels=1\nalias.1=企业\n";
    std::string loaded = "old";
    assert(!storage::readPreferences(config, loaded, err) && err.empty() && loaded.empty());
    assert(storage::writePreferences(config, settings, err));
    assert(storage::readPreferences(config, loaded, err) && loaded == settings);
    assert(!storage::writePreferences(config, settings + "unknown=1\n", err));
    const auto unrelated = dir + "/unrelated.cfg";
    for (const auto& contents : {std::string(),std::string("\r\n\n"),std::string("view=office\nproject=unrelated\n"),
                                 std::string("view=other\n"), std::string("lastSlot=../escape\n"),
                                 std::string("view=terminal\ntextScale=150oops\n"),
                                 std::string("alias.2147483648=企业\n"), std::string("alias.0=企业\n"),
                                 std::string("alias.1=")+std::string(385,'x'),
                                 std::string("view=office\0hidden",18), std::string(129*1024,'x')}) {
        writeBytes(unrelated,contents);
        assert(!storage::readPreferences(unrelated, loaded, err) && loaded == settings);
        assert(!storage::writePreferences(unrelated, settings, err) && readBytes(unrelated) == contents);
    }
    assert(std::remove(unrelated.c_str()) == 0);
    assert(std::remove(file.c_str()) == 0);
#ifdef _WIN32
    std::wstring wideDir(dir.begin(), dir.end());
    assert(_wremove((wideDir + L"/中文偏好.cfg").c_str()) == 0);
    assert(_wremove((wideDir + L"/我的企业.sav").c_str()) == 0);
    assert(_rmdir(dir.c_str()) == 0);
#else
    assert(std::remove(config.c_str()) == 0);
    assert(std::remove(unicode.c_str()) == 0);
    assert(rmdir(dir.c_str()) == 0);
#endif
    return 0;
}
