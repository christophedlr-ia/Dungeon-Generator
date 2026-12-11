#include "gen/Steps.hpp"

#include "dg/algo/Mask.hpp"
#include "dg/algo/Path.hpp"

namespace dg {

std::vector<Point> findPath(const Dungeon& d, const Room& from, const Room& to, bool winding, std::uint32_t noise, const Mask* mazes)
{
    const bool maze = !d.seed.hybrid() && isMaze(d.seed.algorithm);
    const auto cellCost = [&](Point p) {
        const auto [x, y] = p;
        if (x < 3 || y < 3 || x >= d.width() - 3 || y >= d.height() - 3)
            return -1;
        const int room = d.roomAt(x, y);
        if (room == from.id || room == to.id)
            return 5;
        if (room >= 0)
            return 60; // crossing a third room is a last resort
        if (d.at(x, y) == Cell::Corridor)
            return 6; // share existing corridors
        int cost = maze || (mazes && (*mazes)[p]) ? 400 : 10; // walk the maze rather than break its walls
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

    return cheapestPath(d.width(), d.height(), from.center, to.center, maze ? 0 : winding ? 4 : 25, cellCost);
}

void carveCorridor(Dungeon& d, const Corridor& c, bool natural, const Mask* mazes)
{
    const bool maze = !d.seed.hybrid() && isMaze(d.seed.algorithm);
    std::vector<Point> dig;
    for (const Point p : c.path)
        // A maze already has its passages: only the walls in the way are opened.
        if (!maze || !d.isFloor(p.x, p.y))
            dig.push_back(p);
    const int lo = -(c.width - 1) / 2, hi = c.width / 2;
    for (const Point p : dig)
        for (int y = p.y + lo; y <= p.y + hi; ++y)
            for (int x = p.x + lo; x <= p.x + hi; ++x) {
                // Inside rooms the walls stay as they are: only the cell
                // of the path itself may open them.
                const bool pathInRoom = d.roomAt(p.x, p.y) >= 0;
                if (d.isFloor(x, y) || pathInRoom)
                    continue;
                if (mazes && (*mazes)[{x, y}] && Point{x, y} != p)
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
        const bool maze = isMaze(d.seed.algorithm);
        const bool natural = !maze && (isNatural(d.seed.algorithm) || (from.shape == Shape::Cave && to.shape == Shape::Cave));

        Corridor c;
        c.from = link.a;
        c.to = link.b;
        const int roll = rng.range(0, 99);
        c.width = maze ? d.mazeWidth : roll < 45 ? 1 : roll < 80 ? 2 : 3;
        const bool winding = natural || d.seed.algorithm == Algorithm::RandomWalk || rng.chance(25);
        c.path = findPath(d, from, to, winding, static_cast<std::uint32_t>(rng.next()));

        carveCorridor(d, c, natural);
        ++from.degree;
        ++to.degree;
        d.corridors.push_back(std::move(c));
    }
}

void joinMaze(Dungeon& d)
{
    if (d.rooms.empty())
        return;
    Mask reached(d.width(), d.height());
    const auto reach = [&](Point start) {
        for (const Point p : flood(d.width(), d.height(), start, [&](Point p) { return d.isFloor(p.x, p.y) && !reached[p]; }).order)
            reached[p] = 1;
    };
    reach(d.rooms.front().center);

    const auto inMap = [&](Point p) { return p.x >= 3 && p.y >= 3 && p.x < d.width() - 3 && p.y < d.height() - 3; };
    for (int y = 0; y < d.height(); ++y)
        for (int x = 0; x < d.width(); ++x) {
            if (!d.isFloor(x, y) || reached[{x, y}])
                continue;
            // Shortest way through the rock to something already reached.
            const Flood dig = flood(d.width(), d.height(), {x, y}, inMap, [&](Point p) { return reached[p] != 0; });
            if (dig.found)
                for (const Point p : dig.pathFrom(*dig.found))
                    if (d.cells[p] == Cell::Rock) {
                        d.cells[p] = Cell::Corridor;
                        if (isNatural(d.seed.algorithm))
                            d.smoothness[p] = 2;
                    }
            reach({x, y});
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
