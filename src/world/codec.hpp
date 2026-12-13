#pragma once
#include "world.hpp"

namespace world {
namespace engine {
World unpack(const std::string& bytes);
std::uint64_t checksum(const std::string& bytes);
} // namespace engine
} // namespace world
