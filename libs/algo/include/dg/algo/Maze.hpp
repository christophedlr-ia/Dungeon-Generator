#pragma once

#include "dg/algo/Mask.hpp"
#include "dg/core/Rng.hpp"

#include <iterator>
#include <utility>
#include <vector>

namespace dg {

struct Passage {
    Point from, to;
};

enum class MazeStyle {
    Prim,         // grows through a random passage of its frontier: many short dead ends
    Backtracking, // goes on until it is stuck, then back to the last junction: long winding ways
};

// Maze without any loop, from `start` to all that can be reached through the
// passages which `open(from, to)` allows. Skips the nodes already visited, and
// marks the others.
template <typename Open>
std::vector<Passage> growMaze(Point start, Mask& visited, MazeStyle style, Rng& rng, Open&& open)
{
    std::vector<Passage> frontier, maze;
    const auto visit = [&](Point node) {
        visited[node] = 1;
        std::vector<Point> directions(std::begin(Directions), std::end(Directions));
        if (style == MazeStyle::Backtracking)
            rng.shuffle(directions);
        for (const Point dir : directions) {
            const Point n{node.x + dir.x, node.y + dir.y};
            if (visited.inside(n.x, n.y) && !visited[n] && open(node, n))
                frontier.push_back({node, n});
        }
    };
    visit(start);
    while (!frontier.empty()) {
        if (style == MazeStyle::Prim)
            std::swap(frontier[static_cast<std::size_t>(rng.range(0, static_cast<int>(frontier.size()) - 1))], frontier.back());
        const Passage passage = frontier.back();
        frontier.pop_back();
        if (visited[passage.to])
            continue;
        maze.push_back(passage);
        visit(passage.to);
    }
    return maze;
}

} // namespace dg
