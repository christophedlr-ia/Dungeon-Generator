#pragma once

#include "dg/map/Map.hpp"
#include "gen/Seed.hpp"

#include <cstdint>
#include <vector>

namespace dg {

enum class PropKind {
    Stairs, Throne, Carpet, Pillar, Sarcophagus, Chest, Gold, Bookshelf, Table, RuneCircle, Bones, Skull,
    Barrel, Crate, Rubble, Blood, Web, Mushroom, Stalagmite, Candle, Brazier, Torch, Banner
};

struct Prop {
    PropKind kind;
    float x = 0, y = 0;  // centre, in cells
    float size = 1.f;
    float angle = 0.f;
    std::uint32_t variant = 0;
};

enum class LightKind { Flame, Candle, Glow };

struct Light {
    LightKind kind = LightKind::Flame;
    float x = 0, y = 0;
    float radius = 5.f;
    float r = 1.f, g = 1.f, b = 1.f;
};

// A map and what its generation knows besides. The props and the lights only
// preview the mood: they are not exported, being up to other editors.
struct Dungeon : Map {
    Seed seed;
    int mazeWidth = 1; // width of the passages, for mazes
    std::vector<Prop> props;
    std::vector<Light> lights;
};

// Identifiers: part of the format, they never change.
const char* id(Algorithm algorithm);
const char* id(DungeonSize size);

// French labels, UTF-8.
const char* label(Algorithm algorithm);
const char* label(DungeonSize size);

} // namespace dg
