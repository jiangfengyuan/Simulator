#ifndef SIMULATOR_SAVE_HPP
#define SIMULATOR_SAVE_HPP

#include "sim.hpp"
#include <string>

namespace storage {
// UTF-8 paths on all platforms. Failed operations leave the previous
// destination file / in-memory state intact and describe the problem in error.
bool create(const sim::State& state, const std::string& path, std::string& error);
bool save(const sim::State& state, const std::string& path, std::string& error);
bool load(sim::State& state, const std::string& path, std::string& error);
// Only replace a .cfg file containing known display settings, never a database.
bool writePreferences(const std::string& path, const std::string& settings, std::string& error);
}

#endif
