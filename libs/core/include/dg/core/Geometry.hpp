#pragma once

namespace dg {

// Cell of a grid; y goes down.
struct Point {
    int x = 0, y = 0;
    bool operator==(const Point&) const = default;
};

struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
    bool operator==(const Rect&) const = default;
};

// Right, down, left, up. The order is part of the contract: the generation
// draws among them, so that another order would give other dungeons.
constexpr Point Directions[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};

// Squared distance: exact, unlike the distance itself.
constexpr int distance2(Point a, Point b)
{
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

} // namespace dg
