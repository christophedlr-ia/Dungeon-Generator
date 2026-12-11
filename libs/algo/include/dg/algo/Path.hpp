#pragma once

#include "dg/core/Grid.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <optional>
#include <queue>
#include <utility>
#include <vector>

namespace dg {

// What a flood has reached, cell after cell.
struct Flood {
    std::vector<Point> order;   // closest cells first
    Grid<int> parent;           // index of the cell each one was reached from, -1 if it was not
    std::optional<Point> found; // cell which stopped the flood

    bool reached(Point p) const { return parent.at(p.x, p.y, -1) >= 0; }
    // From a reached cell back to the start, both included.
    std::vector<Point> pathFrom(Point p) const
    {
        std::vector<Point> path{p};
        for (auto i = parent.index(p.x, p.y); static_cast<std::size_t>(parent[i]) != i;) {
            i = static_cast<std::size_t>(parent[i]);
            path.push_back(parent.point(i));
        }
        return path;
    }
    // In steps, -1 when unreached.
    Grid<int> distances() const
    {
        Grid<int> out(parent.width(), parent.height(), -1);
        for (const Point p : order) {
            const auto from = static_cast<std::size_t>(parent[p]);
            out[p] = from == parent.index(p.x, p.y) ? 0 : out[from] + 1;
        }
        return out;
    }
};

// Breadth-first, from `start` through the cells which `open(Point)` lets in,
// until one of them satisfies `stop(Point)`.
template <typename Open, typename Stop>
Flood flood(int width, int height, Point start, Open&& open, Stop&& stop)
{
    Flood out;
    out.parent = Grid<int>(width, height, -1);
    if (!out.parent.inside(start.x, start.y))
        return out;
    std::vector<Point> queue{start};
    out.parent[start] = static_cast<int>(out.parent.index(start.x, start.y));
    for (std::size_t i = 0; i < queue.size(); ++i) {
        const Point p = queue[i];
        if (stop(p)) {
            out.found = p;
            break;
        }
        for (const Point dir : Directions) {
            const Point n{p.x + dir.x, p.y + dir.y};
            if (out.parent.inside(n.x, n.y) && out.parent[n] < 0 && open(n)) {
                out.parent[n] = static_cast<int>(out.parent.index(p.x, p.y));
                queue.push_back(n);
            }
        }
    }
    out.order = std::move(queue);
    return out;
}

template <typename Open>
Flood flood(int width, int height, Point start, Open&& open)
{
    return flood(width, height, start, std::forward<Open>(open), [](Point) { return false; });
}

// Dijkstra over the cells and the directions, so that each turn has a cost too.
// `cost(Point)` is the price of entering a cell, negative when it is closed.
// Both ends are included; empty when there is no way.
template <typename Cost>
std::vector<Point> cheapestPath(int width, int height, Point from, Point to, int turnCost, Cost&& cost)
{
    const Grid<int> grid(width, height);
    if (!grid.inside(from.x, from.y) || !grid.inside(to.x, to.y))
        return {};
    std::vector<int> best(grid.size() * 4, std::numeric_limits<int>::max()), parent(grid.size() * 4, -1);
    using Entry = std::pair<int, int>; // cost, state
    std::priority_queue<Entry, std::vector<Entry>, std::greater<>> queue;
    const auto state = [&](Point p, int dir) { return static_cast<int>(grid.index(p.x, p.y)) * 4 + dir; };
    const auto cell = [&](int s) { return grid.point(static_cast<std::size_t>(s / 4)); };

    for (int dir = 0; dir < 4; ++dir) {
        best[static_cast<std::size_t>(state(from, dir))] = 0;
        queue.push({0, state(from, dir)});
    }
    while (!queue.empty()) {
        const auto [spent, s] = queue.top();
        queue.pop();
        if (spent > best[static_cast<std::size_t>(s)])
            continue;
        const Point p = cell(s);
        if (p == to) {
            std::vector<Point> path;
            for (int step = s; step >= 0; step = parent[static_cast<std::size_t>(step)])
                path.push_back(cell(step));
            std::reverse(path.begin(), path.end());
            return path;
        }
        for (int dir = 0; dir < 4; ++dir) {
            const Point n{p.x + Directions[dir].x, p.y + Directions[dir].y};
            if (!grid.inside(n.x, n.y))
                continue;
            const int price = cost(n);
            if (price < 0)
                continue;
            const int total = spent + price + (dir == s % 4 ? 0 : turnCost);
            const int next = state(n, dir);
            if (total < best[static_cast<std::size_t>(next)]) {
                best[static_cast<std::size_t>(next)] = total;
                parent[static_cast<std::size_t>(next)] = s;
                queue.push({total, next});
            }
        }
    }
    return {};
}

} // namespace dg
