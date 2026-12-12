#ifndef SIMULATOR_SAVE_HPP
#define SIMULATOR_SAVE_HPP

#include "sim.hpp"
#include <string>

namespace storage {
// UTF-8 paths on all platforms. Failed operations leave the previous
// destination file / in-memory state intact and describe the problem in error.
bool create(const sim::State& state, const std::string& path, std::string& error);
bool save(const sim::State& state, const std::string& path, std::string& error);
// A second classic client must not replace a newer snapshot.
bool saveIfCurrent(const sim::State& next, const sim::State& expected,
                   const std::string& path, std::string& error);
bool load(sim::State& state, const std::string& path, std::string& error);
bool readPreferences(const std::string& path, std::string& settings, std::string& error);
// Only replace a .cfg file containing known display settings, never a database.
bool writePreferences(const std::string& path, const std::string& settings, std::string& error);
// Used by diagnostic captures and logs. Never truncate an existing file.
bool writeNewFile(const std::string& path, const std::string& data, std::string& error);
}

#endif
