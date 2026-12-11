#pragma once

#include "dg/map/Map.hpp"
#include "dg/render/Noise.hpp"

#include <cstdint>
#include <vector>

namespace dg {

// Colour of the deep rock, which no light reaches.
constexpr Rgb Void{0.030f, 0.026f, 0.042f};

// Floors and walls, before any lighting.
struct GroundImage {
    Rect cells;   // region of the map
    int tile = 0; // pixels per cell
    int width = 0, height = 0;
    // The alpha is not an opacity: it tells how deep in the rock a pixel is,
    // hence how much of it should turn into Void.
    std::vector<std::uint8_t> rgba;
};

GroundImage bakeGround(const Map& map, int tile);
// Only some cells, exactly as they are in the whole image: to redraw what has
// changed. A change shows up to two cells around.
GroundImage bakeGround(const Map& map, int tile, const Rect& cells);

} // namespace dg
