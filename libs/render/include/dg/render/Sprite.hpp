#pragma once

#include "dg/map/Decor.hpp"
#include "dg/map/Map.hpp"

#include <cstdint>
#include <vector>

namespace dg {

// Picture of one object, whose colours are multiplied by their opacity.
struct Sprite {
    int left = 0, top = 0; // first pixel, from the place of the object
    int width = 0, height = 0; // 0 when there is nothing to see
    std::vector<std::uint8_t> rgba;
};

Sprite paintSprite(const Prop& prop, int tile);
// What shines on its own, to be added after the lighting.
Sprite paintGlow(const Prop& prop, int tile);
// Its place is the corner of its first cell.
Sprite paintSprite(const Door& door, int tile);

// Two props with the same look have the same sprites, wherever they are.
Prop looksOf(const Prop& prop);
// Lies on the floor, below all the rest.
bool isFlat(PropKind kind);

} // namespace dg
