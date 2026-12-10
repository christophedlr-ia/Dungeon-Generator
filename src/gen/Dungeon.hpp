#pragma once

#include "gen/Seed.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace dg {

struct Point {
    int x = 0, y = 0;
    bool operator==(const Point&) const = default;
};

constexpr Point Directions[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

enum class Cell : std::uint8_t { Rock, Room, Corridor };

enum class Shape { Rectangle, Octagon, Ellipse, Diamond, Cross, Corner, Tee, Ring, Composite, Cave, Polygon, Ragged };
constexpr int ShapeCount = 12;

enum class Role { Entrance, Boss, Treasure, Hall, Crypt, Library, Ritual, Ossuary, Flooded, Guard, Grotto };

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
};

struct Room {
    int id = 0;
    Rect bounds;
    Shape shape = Shape::Rectangle;
    Role role = Role::Hall;
    std::vector<Point> cells;
    Point center; // floor cell closest to the centroid
    int degree = 0; // number of corridors planned from this room
};

struct Corridor {
    int from = 0, to = 0;
    int width = 1;
    std::vector<Point> path;
};

struct Door {
    Point pos;               // first cell of the opening
    int span = 1;            // number of cells, along x or y
    bool alongX = true;      // the opening spreads along x (passage runs along y)
    bool iron = false;
};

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

struct Dungeon {
    Seed seed;
    std::string name; // UTF-8
    int width = 0, height = 0;
    int mazeWidth = 1; // width of the passages, for mazes

    std::vector<Cell> cells;
    std::vector<std::int16_t> roomIds;     // -1 outside rooms
    std::vector<std::uint8_t> smoothness;  // 0: square walls, 1: rounded, 2: natural cave
    std::vector<std::uint8_t> water;

    std::vector<Room> rooms;
    std::vector<Corridor> corridors;
    std::vector<Door> doors;
    std::vector<Prop> props;
    std::vector<Light> lights;

    std::size_t index(int x, int y) const { return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x); }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < width && y < height; }
    Cell at(int x, int y) const { return inside(x, y) ? cells[index(x, y)] : Cell::Rock; }
    bool isFloor(int x, int y) const { return at(x, y) != Cell::Rock; }
    int roomAt(int x, int y) const { return inside(x, y) ? roomIds[index(x, y)] : -1; }
    // Text dump, for tests and debugging.
    std::string ascii() const;
};

// French labels, UTF-8.
const char* label(Shape shape);
const char* label(Role role);
const char* label(Algorithm algorithm);
const char* label(DungeonSize size);

} // namespace dg
