#pragma once

#include "dg/map/Map.hpp"

#include <cstdint>
#include <optional>
#include <set>
#include <vector>

namespace dg {

// Changes by hand of the structure of a map.
//
// The walls are not stored: a wall is a rock cell next to a floor. Building a
// wall thus turns a floor into rock, and removing one turns it into floor, so
// that walls and floors can never disagree.
//
// Every function records what it touches in `Changes`; tidy() then brings up to
// date whatever derives from the cells: cells, bounds and centre of the rooms,
// paths of the corridors, doors left in the rock. Nothing else is ever fixed,
// nor joined: what remains odd is for findMapAnomalies() to report, and for the
// user to deal with.

struct Changes {
    Rect cells;          // cells which have changed; w == 0 when none
    std::set<int> rooms; // rooms which gained or lost cells
    bool doors = false;
    bool corridors = false;

    void add(Point p);
    void add(const Rect& r);
    void add(const Changes& other);
    bool empty() const { return cells.w == 0 && rooms.empty() && !doors && !corridors; }
};

// Smallest box holding both; an empty one (w == 0) holds nothing.
Rect around(const Rect& a, const Rect& b);

// --- Cells ----------------------------------------------------------------------
// All of them return whether something has changed. Outside the map, they do
// nothing: see growToHold().

// Rock next to a floor, beside it or on a corner.
bool isWall(const Map& map, Point p);

// A cell of the room `room`, or of a corridor when it is -1. It stays dry and
// keeps its smoothness when it was already a floor.
bool setFloor(Map& map, Point p, int room, std::uint8_t smoothness, Changes& changes);
bool setRock(Map& map, Point p, Changes& changes);
// Floors only.
bool setWater(Map& map, Point p, bool water, Changes& changes);
bool setSmoothness(Map& map, Point p, std::uint8_t smoothness, Changes& changes);

// The floor which a wall would join: a corridor beside it first, then any floor
// beside it, then on a corner.
std::optional<Point> floorBeside(const Map& map, Point wall);
// Turns a wall into the floor next to it: same room or corridor, same
// smoothness.
bool removeWall(Map& map, Point wall, Changes& changes);

// The rock to dig from a wall, straight through it, to join the floors on both
// sides; at most `thickest` cells. Empty when there is no such way.
std::vector<Point> openingAt(const Map& map, Point wall, int thickest = 3);

// --- Rooms and corridors --------------------------------------------------------

// A room without any cell yet: setFloor() gives it some, or tidy() removes it.
int addRoom(Map& map, Role role, Shape shape);
// A corridor which follows these cells; its ends lead to the rooms they touch.
int addCorridor(Map& map, std::vector<Point> path, int width, Changes& changes);
// The room at this cell, or else beside it; -1 when there is none.
int roomNear(const Map& map, Point p);

// --- Doors ----------------------------------------------------------------------

std::vector<Point> cellsOf(const Door& door);
Rect boundsOf(const Door& door);
// Null when there is none.
const Door* doorAt(const Map& map, Point p);

// The door which would close the passage through this floor cell: across it,
// and as wide as it, up to `widest` cells. A single cell when the floor is open
// on all sides.
Door fitDoor(const Map& map, Point p, bool iron, int widest = 4);
// The id is a fresh one, whatever `door` has.
int addDoor(Map& map, Door door, Changes& changes);
bool removeDoor(Map& map, int id, Changes& changes);
// The door with the same id.
bool changeDoor(Map& map, const Door& door, Changes& changes);

// --- Afterwards -----------------------------------------------------------------

// Brings what derives from the cells up to date: the rooms which have lost
// all of their cells disappear, as do the doors left whole in the rock. A
// corridor cut by the rock falls into the pieces which still hold together,
// each a corridor; corridor floor given back carries on a corridor which led
// nowhere, to another piece of it or to a room. Nothing but the corridors'
// own floor is ever joined: no corridor, no floor and no door is made.
void tidy(Map& map, Changes& changes);

// Grows the map until the box lies inside, with `margin` cells around it.
// Returns where the former corner of the map now is: everything has moved by
// that much.
Point growToHold(Map& map, const Rect& box, int margin);

} // namespace dg
