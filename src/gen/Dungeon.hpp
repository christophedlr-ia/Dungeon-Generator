#pragma once

#include "dg/map/Decor.hpp"
#include "dg/map/Map.hpp"
#include "gen/Seed.hpp"

#include <cstdint>
#include <vector>

namespace dg {

// A map and what its generation knows besides. The props and the lights only
// preview the mood: they are not exported, being up to other editors.
struct Dungeon : Map {
    Seed seed;
    int mazeWidth = 1; // width of the passages, for mazes
    int wantedRooms = 0; // 0: up to the algorithm
    int additions = 0; // portions, rooms and corridors set by hand
    int edits = 0;     // changes by hand of the cells and the doors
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
