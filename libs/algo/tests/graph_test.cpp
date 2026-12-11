// Links, mazes and tiles.
#include "dg/algo/Graph.hpp"
#include "dg/algo/Maze.hpp"
#include "dg/algo/Wave.hpp"

#include "check.hpp"

#include <algorithm>
#include <stdexcept>

using namespace dg;

namespace {

void trees()
{
    CHECK(spanningTree({}).empty() && spanningTree({{3, 3}}).empty());
    CHECK((spanningTree({{0, 0}, {10, 0}, {3, 0}, {6, 1}}) == std::vector<Link>{{0, 2}, {2, 3}, {3, 1}}));

    Rng rng(1);
    std::vector<Point> points;
    for (int i = 0; i < 60; ++i)
        points.push_back({rng.range(0, 99), rng.range(0, 99)});
    const auto tree = spanningTree(points);
    const auto pairs = pairsByDistance(points);
    CHECK(tree.size() == 59 && pairs.size() == 60 * 59 / 2);
    CHECK(std::is_sorted(pairs.begin(), pairs.end(), [](const Pair& a, const Pair& b) { return a.distance2 < b.distance2; }));

    // Kruskal, over the same points, must find a tree of the same cost.
    const auto squared = [&](Link l) { return distance2(points[static_cast<std::size_t>(l.a)], points[static_cast<std::size_t>(l.b)]); };
    Groups groups(60), kruskal(60);
    int cost = 0, other = 0;
    for (const Link& link : tree) {
        CHECK(groups.join(link.a, link.b));
        cost += squared(link);
    }
    for (const Pair& pair : pairs)
        if (kruskal.join(pair.link.a, pair.link.b))
            other += pair.distance2;
    CHECK(cost == other && groups.together(0, 59) && !groups.join(4, 8));
    CHECK(!Groups(2).together(0, 1));
}

void mazes()
{
    for (const MazeStyle style : {MazeStyle::Prim, MazeStyle::Backtracking}) {
        Rng rng(9);
        Mask visited(12, 8);
        Groups groups(12 * 8);
        // A wall in the middle, with a single gap.
        const auto maze = growMaze({0, 0}, visited, style, rng, [](Point a, Point b) { return a.x / 6 == b.x / 6 || a.y == 3; });
        CHECK(maze.size() == 12 * 8 - 1 && std::count(visited.begin(), visited.end(), 1) == 12 * 8);
        for (const Passage& p : maze) // without any loop
            CHECK(groups.join(static_cast<int>(visited.index(p.from.x, p.from.y)), static_cast<int>(visited.index(p.to.x, p.to.y))));
    }
    // Backtracking makes longer ways, hence fewer dead ends.
    const auto deadEnds = [](MazeStyle style) {
        Rng rng(9);
        Mask visited(20, 20);
        Grid<int> degree(20, 20);
        for (const Passage& p : growMaze({0, 0}, visited, style, rng, [](Point, Point) { return true; }))
            ++degree[p.from], ++degree[p.to];
        return std::count(degree.begin(), degree.end(), 1);
    };
    CHECK(deadEnds(MazeStyle::Backtracking) < deadEnds(MazeStyle::Prim));
}

void waves()
{
    // Pipes: each side is either closed or open.
    std::vector<WaveTile> tiles;
    for (int mask = 0; mask < 16; ++mask)
        tiles.push_back({{mask & 1, mask >> 1 & 1, mask >> 2 & 1, mask >> 3 & 1}, 1 + mask});
    tiles.erase(tiles.begin() + 1, tiles.begin() + 3);
    int solved = 0;
    for (std::uint64_t seed = 0; seed < 20; ++seed) {
        Rng rng(seed);
        const auto out = collapseWave(10, 7, tiles, 0, rng);
        if (out.empty())
            continue;
        ++solved;
        CHECK(out.size() == 70);
        const auto side = [&](int x, int y, std::size_t s) { return x < 0 || y < 0 || x >= 10 || y >= 7 ? 0 : tiles[out[static_cast<std::size_t>(y * 10 + x)]].sides[s]; };
        for (int y = 0; y < 7; ++y)
            for (int x = 0; x < 10; ++x)
                for (std::size_t s = 0; s < 4; ++s)
                    CHECK(side(x, y, s) == side(x + Directions[s].x, y + Directions[s].y, (s + 2) % 4));
    }
    CHECK(solved == 20);

    // No solution: it must give up rather than run forever.
    Rng rng(1);
    CHECK(collapseWave(3, 3, {{{0, 0, 1, 0}, 1}}, std::nullopt, rng).empty());
    CHECK(collapseWave(3, 3, {{{1, 1, 1, 1}, 1}}, 0, rng).empty());
    CHECK(collapseWave(3, 3, {{{1, 1, 1, 1}, 1}}, std::nullopt, rng).size() == 9);
    CHECK(collapseWave(0, 3, tiles, 0, rng).empty());

    const auto rejects = [&](const std::vector<WaveTile>& wrong) {
        try {
            collapseWave(2, 2, wrong, 0, rng);
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    CHECK(rejects({}) && rejects({{{0, 0, 0, 0}, 0}}) && rejects({{{-1, 0, 0, 0}, 1}}) && rejects(std::vector<WaveTile>(257)));
}

} // namespace

int main()
{
    trees();
    mazes();
    waves();
    return failures ? 1 : 0;
}
