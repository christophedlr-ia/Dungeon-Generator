#include "gen/Steps.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <queue>

namespace dg {

namespace {

// Dijkstra over (cell, direction): the direction allows a cost on each turn.
std::vector<Point> findPath(const Dungeon& d, const Room& from, const Room& to, bool winding, std::uint32_t noise)
{
    const auto cellCost = [&](int x, int y) {
        const int room = d.roomAt(x, y);
        if (room == from.id || room == to.id)
            return 5;
        if (room >= 0)
            return 60; // crossing a third room is a last resort
        if (d.at(x, y) == Cell::Corridor)
            return 6; // share existing corridors
        int cost = 10;
        if (winding)
            cost += static_cast<int>(hashCell(x / 2, y / 2, noise) % 30u);
        // Do not run along room walls, it would knock them down.
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx) {
                const int near = d.roomAt(x + dx, y + dy);
                if (near >= 0)
                    cost += near == from.id || near == to.id ? 2 : 6;
            }
        return cost;
    };

    const std::size_t count = d.cells.size() * 4;
    std::vector<int> best(count, std::numeric_limits<int>::max());
    std::vector<int> parent(count, -1);
    using Entry = std::pair<int, int>; // cost, state
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    const auto state = [&](Point p, int dir) { return static_cast<int>(d.index(p.x, p.y)) * 4 + dir; };

    for (int dir = 0; dir < 4; ++dir) {
        best[static_cast<std::size_t>(state(from.center, dir))] = 0;
        queue.push({0, state(from.center, dir)});
    }
    const int turnCost = winding ? 4 : 25;
    while (!queue.empty()) {
        const auto [cost, s] = queue.top();
        queue.pop();
        if (cost > best[static_cast<std::size_t>(s)])
            continue;
        const Point p{(s / 4) % d.width, (s / 4) / d.width};
        if (p == to.center) {
            std::vector<Point> path;
            for (int cur = s; cur >= 0; cur = parent[static_cast<std::size_t>(cur)])
                path.push_back({(cur / 4) % d.width, (cur / 4) / d.width});
            std::reverse(path.begin(), path.end());
            return path;
        }
        for (int dir = 0; dir < 4; ++dir) {
            const Point n{p.x + Directions[dir].x, p.y + Directions[dir].y};
            if (n.x < 3 || n.y < 3 || n.x >= d.width - 3 || n.y >= d.height - 3)
                continue;
            const int total = cost + cellCost(n.x, n.y) + (dir == s % 4 ? 0 : turnCost);
            const int ns = state(n, dir);
            if (total < best[static_cast<std::size_t>(ns)]) {
                best[static_cast<std::size_t>(ns)] = total;
                parent[static_cast<std::size_t>(ns)] = s;
                queue.push({total, ns});
            }
        }
    }
    return {};
}

} // namespace

void carveCorridor(Dungeon& d, const Corridor& c, bool natural)
{
    const int lo = -(c.width - 1) / 2, hi = c.width / 2;
    for (const Point p : c.path)
        for (int y = p.y + lo; y <= p.y + hi; ++y)
            for (int x = p.x + lo; x <= p.x + hi; ++x) {
                // Inside rooms the walls stay as they are: only the cell
                // of the path itself may open them.
                const bool pathInRoom = d.roomAt(p.x, p.y) >= 0;
                if (d.isFloor(x, y) || pathInRoom)
                    continue;
                d.cells[d.index(x, y)] = Cell::Corridor;
                if (natural)
                    d.smoothness[d.index(x, y)] = 2;
            }
}

void digCorridors(Dungeon& d, const std::vector<Link>& links, Rng& rng)
{
    for (const Link& link : links) {
        Room& from = d.rooms[static_cast<std::size_t>(link.a)];
        Room& to = d.rooms[static_cast<std::size_t>(link.b)];
        const bool natural = d.seed.algorithm == Algorithm::Cavern || (from.shape == Shape::Cave && to.shape == Shape::Cave);

        Corridor c;
        c.from = link.a;
        c.to = link.b;
        const int roll = rng.range(0, 99);
        c.width = roll < 45 ? 1 : roll < 80 ? 2 : 3;
        const bool winding = natural || d.seed.algorithm == Algorithm::RandomWalk || rng.chance(25);
        c.path = findPath(d, from, to, winding, static_cast<std::uint32_t>(rng.next()));

        carveCorridor(d, c, natural);
        ++from.degree;
        ++to.degree;
        d.corridors.push_back(std::move(c));
    }
}

void placeDoors(Dungeon& d, Rng& rng)
{
    std::vector<bool> taken(d.cells.size(), false);
    const auto tryDoor = [&](Point p, Point dir) {
        // Extent of the opening, perpendicular to the passage.
        const Point side{dir.y != 0 ? 1 : 0, dir.x != 0 ? 1 : 0};
        Point first = p;
        for (int i = 0; i < 3 && d.isFloor(first.x - side.x, first.y - side.y); ++i)
            first = {first.x - side.x, first.y - side.y};
        int span = 0;
        while (span < 4 && d.isFloor(first.x + side.x * span, first.y + side.y * span))
            ++span;
        if (span > 3 || d.isFloor(first.x - side.x, first.y - side.y))
            return;
        for (int i = 0; i < span; ++i) {
            const Point c{first.x + side.x * i, first.y + side.y * i};
            if (d.at(c.x, c.y) != Cell::Corridor || d.smoothness[d.index(c.x, c.y)] == 2)
                return;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    if (taken[d.index(c.x + dx, c.y + dy)])
                        return;
            if (!d.isFloor(c.x + dir.x, c.y + dir.y) || !d.isFloor(c.x - dir.x, c.y - dir.y))
                return;
        }
        if (!rng.chance(80))
            return; // open passage
        for (int i = 0; i < span; ++i)
            taken[d.index(first.x + side.x * i, first.y + side.y * i)] = true;
        d.doors.push_back({first, span, side.x == 1, rng.chance(25)});
    };

    for (const Corridor& c : d.corridors)
        for (std::size_t i = 1; i < c.path.size(); ++i) {
            const Point a = c.path[i - 1], b = c.path[i];
            const bool ra = d.at(a.x, a.y) == Cell::Room, rb = d.at(b.x, b.y) == Cell::Room;
            if (ra == rb)
                continue;
            const Point door = ra ? b : a, room = ra ? a : b;
            const auto& shape = d.rooms[static_cast<std::size_t>(d.roomAt(room.x, room.y))].shape;
            if (shape != Shape::Cave)
                tryDoor(door, {b.x - a.x, b.y - a.y});
        }
}

} // namespace dg
