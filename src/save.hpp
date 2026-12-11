#ifndef SIMULATOR_SAVE_HPP
#define SIMULATOR_SAVE_HPP

#include "sim.hpp"
#include <string>

namespace storage {
// UTF-8 paths on all platforms. Failed operations leave the previous
// destination file / in-memory state intact and describe the problem in error.
bool save(const sim::State& state, const std::string& path, std::string& error);
bool load(sim::State& state, const std::string& path, std::string& error);
}

#endif
