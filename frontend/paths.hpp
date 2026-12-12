#pragma once

#include "game.hpp"

namespace gui {
// Called once, after SDL_Init. The game and tests only need the resolved options.
bool resolvePaths(Options& options, std::string& error);
std::string uniqueTag();
} // namespace gui
