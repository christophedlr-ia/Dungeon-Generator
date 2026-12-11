#pragma once

#include "gen/Dungeon.hpp"

#include <string>

namespace dg {

// A single room or corridor, made to measure, to be set on a map like a
// portion. `turns` are quarter turns, clockwise; the mirror comes first.

struct RoomRequest {
    Role role = Role::Hall;
    Shape shape = Shape::Rectangle; // a rectangle instead when there is too little space
    int width = 9, height = 7;      // before it is turned
    int turns = 0;
    bool mirrored = false;
    std::string text = {}; // same one, same room
};
Dungeon generateRoom(const RoomRequest& request);

// How the walls of a corridor look.
enum class CorridorKind { Built, Rounded, Natural };
constexpr int CorridorKindCount = 3;

enum class CorridorShape { Straight, Bend, Offset, Tee, Cross, Winding };
constexpr int CorridorShapeCount = 6;

struct CorridorRequest {
    CorridorKind kind = CorridorKind::Built;
    CorridorShape shape = CorridorShape::Straight;
    int length = 12, width = 2;
    int turns = 0;
    bool mirrored = false;
    std::string text = {};
};
// Leads to no room. A tee or a cross is made of two corridors.
Dungeon generateCorridor(const CorridorRequest& request);

constexpr int MostRoomSide = 40, MostCorridorLength = 80, MostCorridorWidth = 5;

// French labels, UTF-8.
const char* label(CorridorKind kind);
const char* label(CorridorShape shape);

} // namespace dg
