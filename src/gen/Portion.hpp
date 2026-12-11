#pragma once

#include "gen/Dungeon.hpp"

#include <string>

namespace dg {

// A piece of dungeon, to be set by hand on a map.
struct PortionRequest {
    Algorithm algorithm = Algorithm::Partition;
    DungeonSize size = DungeonSize::Small;
    int rooms = 0; // as close to it as possible; 0: up to the algorithm
    std::string text = {};
    // Whether it may have one: the rest of the map may already do.
    bool entrance = true, throne = true;
};

// Same request, same portion. It is in one piece and cropped, with some rock
// around its floors.
Dungeon generatePortion(const PortionRequest& request);

// Nothing but rock.
Dungeon blankDungeon(DungeonSize size);

// Whether the portion would neither overlap nor touch what the map already has,
// its top left corner being at `at`, even out of the map. When it may touch,
// two rooms still need a wall between them, but a corridor opens onto anything.
bool fits(const Map& map, const Map& portion, Point at, bool mayTouch = false);

// The map once grown to hold the portion, in its current coordinates.
Rect extended(const Map& map, const Map& portion, Point at);

// Marks a map made from a seed as changed by hand, before its first change.
void markManual(Dungeon& d);

// Sets the portion on the map, which grows as needed, and joins nothing.
Dungeon placePortion(const Dungeon& map, const Dungeon& portion, Point at);

} // namespace dg
