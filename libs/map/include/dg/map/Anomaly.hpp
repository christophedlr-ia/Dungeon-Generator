#pragma once

#include "dg/map/MapFile.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dg {

// Something wrong in a layer. Anomalies are worked out on demand, never stored,
// and never prevent saving: it is up to the user to fix them.
struct Anomaly {
    enum class Kind {
        DuplicateId,
        DuplicateKey,
        OutsideMap,     // the entity left the map
        NotFloor,       // its cell is not a floor
        MissingRoom,
        MissingSource,  // the entity it comes from, or the whole layer
        MissingElement, // annotations about an element which the map does not have
        // Of the structure of the map itself.
        SplitRoom,      // the cells of a room are in several pieces
        StrayCell,      // a room cell without any room, or a corridor cell within one
        DoorInRock,     // some cells of the door are not floors
        OpenDoor,       // the door closes no passage: no wall at its ends
        DoorsOverlap,
        BrokenCorridor, // its path has gaps
        CorridorInRock, // some cells of its path are not floors
    };
    // What to highlight: `id` is the one of an entity of the layer, or of an
    // element of the map for the annotations and the structure.
    enum class Target { Entity, Room, Corridor, Door, Cells };

    Kind kind;
    Target target = Target::Entity;
    int id = 0;
    std::string reason; // French sentence for the user, UTF-8
    std::optional<Rect> area = {}; // where it is on the map, in cells, when known
};

// Those of one layer only: the others are up to their own editors.
std::vector<Anomaly> findAnomalies(const MapFile& file, std::string_view layer);

// Those of the structure, for the map editor. Isolated areas, dead ends and
// rooms without any way in are not anomalies: they may well be wanted.
std::vector<Anomaly> findMapAnomalies(const Map& map);

} // namespace dg
