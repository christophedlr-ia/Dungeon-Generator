#pragma once

#include "dg/core/Geometry.hpp"
#include "dg/core/Grid.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace dg {

enum class Cell : std::uint8_t { Rock, Room, Corridor };

enum class Shape { Rectangle, Octagon, Ellipse, Diamond, Cross, Corner, Tee, Ring, Composite, Cave, Polygon, Ragged };
constexpr int ShapeCount = 12;

enum class Role { Entrance, Boss, Treasure, Hall, Crypt, Library, Ritual, Ossuary, Flooded, Guard, Grotto };
constexpr int RoleCount = 11;

// Ids are fixed: they are what everything else refers to. Keys and names belong
// to the user, who may leave them empty.
struct Room {
    int id = 0;
    Rect bounds;
    Shape shape = Shape::Rectangle;
    Role role = Role::Hall;
    std::vector<Point> cells;
    Point center;   // floor cell closest to the centroid
    int degree = 0; // number of corridors planned from this room
    std::string key, name;
};

struct Corridor {
    int from = 0, to = 0; // rooms; -1 when it leads to none
    int width = 1;
    std::vector<Point> path;
    int id = 0;
    // Kept in memory only, never written: the corridor it is a piece of, once
    // cut by an edit, so that opening the cut joins the same pieces again.
    int cutFrom = -1;

    int lineage() const { return cutFrom >= 0 ? cutFrom : id; }
};

struct Door {
    Point pos;           // first cell of the opening
    int span = 1;        // number of cells, along x or y
    bool alongX = true;  // the opening spreads along x (passage runs along y)
    bool iron = false;
    int id = 0;
};

// Program which wrote a part of the file.
struct Author {
    std::string name, version;
    bool operator==(const Author&) const = default;
};

// What the map was generated from.
struct Origin {
    std::string code, algorithm, size, text;
    bool operator==(const Origin&) const = default;
};

// The structure of a dungeon, which every editor reads and only the map editor
// writes.
struct Map {
    Author author;
    Origin origin;
    std::string name; // UTF-8

    // All of the same size.
    Grid<Cell> cells;
    Grid<std::int16_t> roomIds;     // -1 outside rooms
    Grid<std::uint8_t> smoothness;  // 0: square walls, 1: rounded, 2: natural cave
    Grid<std::uint8_t> water;

    std::vector<Room> rooms;
    std::vector<Corridor> corridors;
    std::vector<Door> doors;

    // Lower bounds of the next ids: an id is never given twice, not even after
    // its element has been removed. Not saved: the files are never read back
    // by the map editor.
    int nextRoomId = 0, nextCorridorId = 0, nextDoorId = 0;

    // Back to solid rock, without any element.
    void resize(int width, int height);

    int width() const { return cells.width(); }
    int height() const { return cells.height(); }
    std::size_t index(int x, int y) const { return cells.index(x, y); }
    bool inside(int x, int y) const { return cells.inside(x, y); }
    Cell at(int x, int y) const { return cells.at(x, y, Cell::Rock); }
    bool isFloor(int x, int y) const { return at(x, y) != Cell::Rock; }
    int roomAt(int x, int y) const { return roomIds.at(x, y, -1); }

    // Null when there is none. An id is not a position in `rooms`: rooms may
    // have been deleted.
    const Room* findRoom(int id) const;
    const Corridor* findCorridor(int id) const;
    const Door* findDoor(int id) const;
    Room* findRoom(int id);
    Corridor* findCorridor(int id);
    Door* findDoor(int id);

    // Fresh ids, above every id in use or used before.
    int newRoomId();
    int newCorridorId();
    int newDoorId();

    // Text dump, for tests and debugging.
    std::string ascii() const;
};

// Identifiers: part of the format, they never change.
const char* id(Shape shape);
const char* id(Role role);

// French labels, UTF-8.
const char* label(Shape shape);
const char* label(Role role);

} // namespace dg
