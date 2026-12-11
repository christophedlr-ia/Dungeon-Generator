#pragma once

#include "dg/map/Edit.hpp"
#include "gen/Dungeon.hpp"

#include <vector>

namespace dg {

// Changes by hand of the structure of a dungeon, on top of those of dg/map/Edit:
// the tools of the editor, the growth of the map, and the preview of the
// furniture, which follows the walls. Nothing is ever joined nor fixed on the
// user's behalf: findMapAnomalies() tells what remains odd.

enum class Tool {
    RoomFloor, CorridorFloor, EraseFloor, // floors
    AddWall, RemoveWall, Opening,         // walls
    WoodDoor, IronDoor, RemoveDoor,       // doors
    Flood, Dry, Cut, Rounded, Natural,    // nature of the floors
};

// One gesture of the mouse: the cells it went over, in order, each once. They
// may lie outside the map.
struct Stroke {
    Tool tool = Tool::RoomFloor;
    std::vector<Point> cells;
};

// What a stroke would change, to show it before it is applied.
struct Plan {
    std::vector<Point> cells; // in order
    std::vector<Door> doors;  // to add or to remove
    int room = -1;            // that the floors join; -1 for a new one
};
Plan plan(const Map& map, const Stroke& stroke);

// Ways to fill a rectangle chosen by the user.
enum class Fill { Erase, Room, NewRoom, Corridor, Flood, Dry, Cut, Rounded, Natural };

struct EditResult {
    Point shift;        // where the former corner of the map is now
    bool grown = false; // the map is larger: it must all be drawn again
    Changes changes;    // in the coordinates of the map after the change
    bool done() const { return !changes.empty(); }
};

// The map once grown for this change, in its current coordinates: to check its
// size beforehand.
Rect boundsAfter(const Map& map, const Stroke& stroke);
Rect boundsAfter(const Map& map, const Rect& area, Fill fill);

// Both grow the map when floors go beyond it, or too close to its sides.
EditResult applyStroke(Dungeon& d, const Stroke& stroke);
EditResult fillArea(Dungeon& d, const Rect& area, Fill fill);

// Changes of a single room or door, with the functions of dg/map/Edit.
EditResult setRole(Dungeon& d, int room, Role role);
EditResult editDoor(Dungeon& d, const Door& door);  // same id
EditResult deleteDoor(Dungeon& d, int id);

// To call after any other change: brings what derives from the cells up to
// date, the preview of the furniture included, and counts the change.
void finishEdit(Dungeon& d, Changes& changes);

// Grows the map, the furniture with it. See growToHold().
Point growDungeon(Dungeon& d, const Rect& box, int margin);

// Rock kept around the floors; the map grows by more at once, so that it does
// not at each stroke.
constexpr int EditMargin = 3, EditGrowth = 10;

// French labels, UTF-8.
const char* label(Tool tool);
const char* label(Fill fill);

} // namespace dg
