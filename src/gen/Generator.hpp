#pragma once

#include "gen/Dungeon.hpp"

namespace dg {

// Pure function of the seed: same seed, same dungeon.
Dungeon generate(const Seed& seed);

} // namespace dg
