#pragma once

#include "gen/Dungeon.hpp"

#include <cstdint>
#include <vector>

namespace dg {

// Dungeon fully drawn on the CPU: stones, walls, furniture and lighting.
struct BakedImage {
    int tile = 0; // pixels per cell
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
};

BakedImage bake(const Dungeon& dungeon, int tile);

} // namespace dg
