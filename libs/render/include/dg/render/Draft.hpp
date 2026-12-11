#pragma once

#include "dg/render/Ground.hpp"
#include "dg/render/LightMap.hpp"
#include "dg/render/Sprite.hpp"

#include <vector>

namespace dg {

struct DraftProp {
    Prop prop;
    Sprite sprite, glow;
};

// All the slow part of showing a map. It needs neither window nor graphics card,
// so that it may run in the background.
struct Draft {
    int tile = 0;
    GroundImage ground;
    LightMap light;
    std::vector<Door> doors;
    std::vector<Sprite> doorSprites;
    std::vector<DraftProp> props;
    std::vector<Light> lights;
};

// Without any light, the map is shown in plain daylight.
Draft prepare(const Map& map, const std::vector<Prop>& props, const std::vector<Light>& lights, int tile);

} // namespace dg
