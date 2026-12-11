// Masks, floods, paths, reliefs and regions.
#include "dg/algo/Mask.hpp"
#include "dg/algo/Path.hpp"
#include "dg/algo/Relief.hpp"
#include "dg/algo/Split.hpp"
#include "dg/algo/Voronoi.hpp"
#include "dg/algo/Walk.hpp"

#include "check.hpp"

#include <algorithm>
#include <string>

using namespace dg;

namespace {

Mask draw(const std::vector<std::string>& rows)
{
    Mask m(static_cast<int>(rows[0].size()), static_cast<int>(rows.size()));
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x)
            m[{x, y}] = rows[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)] == '#';
    return m;
}

void masks()
{
    const auto parts = components(draw({"##..", "..#.", "..##"})); // corners do not touch
    CHECK(parts.size() == 2 && parts[0].size() == 2 && parts[1].size() == 3 && parts[1][0] == Point{2, 1});
    CHECK(components(Mask(3, 3)).empty() && components(Mask()).empty());

    const Mask m = draw({"###", "#.#", "..."});
    CHECK(neighbours(m, {1, 1}) == 3 && neighbours(m, {0, 0}) == 2);
    Mask filled = m;
    fillGaps(filled, 3);
    CHECK(filled == draw({"###", "###", "..."}));

    // A hole is filled, a speck disappears.
    Mask cave(9, 9, 1);
    cave[{4, 4}] = 0;
    smooth(cave);
    CHECK(cave.at(4, 4) == 1 && cave.at(0, 0) == 0);
    Mask speck(9, 9);
    speck[{4, 4}] = 1;
    smooth(speck);
    CHECK(speck == Mask(9, 9));
}

void floods()
{
    const Mask open = draw({"###.#", "..#.#", "###.#"});
    const auto isOpen = [&](Point p) { return open[p] != 0; };
    const Flood all = flood(5, 3, {0, 0}, isOpen);
    CHECK(all.order.size() == 7 && all.reached({0, 2}) && !all.reached({4, 0}) && !all.reached({9, 9}) && !all.found);
    const Grid<int> steps = all.distances();
    CHECK(steps[{0, 0}] == 0 && steps[{0, 2}] == 6 && steps[{4, 0}] == -1);
    const auto way = all.pathFrom({0, 2});
    CHECK(way.size() == 7 && way.front() == Point{0, 2} && way.back() == Point{0, 0});

    const Flood first = flood(5, 3, {0, 0}, isOpen, [](Point p) { return p.y == 1; });
    CHECK(first.found == Point{2, 1});
    CHECK(flood(5, 3, {-1, 0}, isOpen).order.empty());
}

void paths()
{
    const Mask open = draw({"#####", "#...#", "#####"});
    const auto cost = [&](Point p) { return open[p] ? 1 : -1; };
    const auto way = cheapestPath(5, 3, {0, 1}, {4, 1}, 0, cost);
    CHECK(way.size() == 7 && way.front() == Point{0, 1} && way.back() == Point{4, 1});
    for (std::size_t i = 1; i < way.size(); ++i)
        CHECK(distance2(way[i - 1], way[i]) == 1 && open[way[i]]);
    // Straight ahead, once it is cheaper.
    CHECK(cheapestPath(5, 3, {0, 1}, {4, 1}, 0, [&](Point p) { return open[p] ? 5 : 1; }).size() == 5);
    // Turns are dear: a single one, rather than a staircase.
    const auto flat = cheapestPath(9, 9, {0, 0}, {8, 8}, 10, [](Point) { return 1; });
    int turns = 0;
    for (std::size_t i = 2; i < flat.size(); ++i)
        turns += flat[i].x - flat[i - 1].x != flat[i - 1].x - flat[i - 2].x;
    CHECK(flat.size() == 17 && turns == 1);
    // No way, or no goal.
    CHECK(cheapestPath(5, 3, {0, 1}, {2, 1}, 0, cost).empty() && cheapestPath(5, 3, {0, 1}, {9, 9}, 0, cost).empty());
    CHECK(cheapestPath(5, 3, {0, 1}, {0, 1}, 0, cost) == std::vector<Point>{{0, 1}});
}

// These values must never change: the same seed has to give the same dungeon.
void reliefs()
{
    std::uint32_t h = 0;
    int least = 0, most = 0;
    for (int y = 0; y < 64; ++y)
        for (int x = 0; x < 64; ++x) {
            const int p = perlin(x, y, 8, 42), s = simplex(x, y, 11, 42);
            h = hashCell(p, s, h);
            least = std::min(least, p), most = std::max(most, p);
        }
    CHECK(h == 1574164868u);
    CHECK(least < -2000 && most > 2000 && least > -12000 && most < 12000);

    Rng rng(7), again(7);
    const Grid<int> terrain = diamondSquare(60, 42, {}, rng);
    CHECK(terrain.width() == 65 && terrain.height() == 49 && terrain == diamondSquare(60, 42, {}, again));
    h = 0;
    for (const int value : terrain)
        h = hashCell(value, 0, h);
    CHECK(h == 1856458564u);

    std::vector<int> values;
    for (int i = 0; i < 200; ++i)
        values.push_back((i * 77) % 200);
    CHECK(percentile(values, 0) == 0 && percentile(values, 50) == 100 && percentile(values, 99) == 198);
    CHECK(percentile({5}, 99) == 5);
}

void regions()
{
    const std::vector<Point> sites{{2, 2}, {7, 2}};
    const Grid<int> owners = voronoi(10, 6, {1, 1, 8, 4}, sites);
    CHECK(owners[{0, 0}] == -1 && owners[{1, 1}] == 0 && owners[{8, 4}] == 1);
    const auto moved = relaxed(sites, owners);
    CHECK(moved.size() == 2 && moved[0].x == 2 && moved[0].y == 2);
    CHECK(voronoi(3, 3, {0, 0, 3, 3}, {}) == Grid<int>(3, 3, -1));
    CHECK(voronoi(3, 3, {-5, -5, 20, 20}, {{1, 1}}) == Grid<int>(3, 3, 0)); // an area which overflows

    Rng rng(3);
    for (int i = 0; i < 2000; ++i) {
        const Rect area{rng.range(0, 50), rng.range(0, 50), rng.range(5, 90), rng.range(5, 90)};
        if (!canSplit(area, 11))
            continue;
        const auto [a, b] = split(area, 11, rng);
        CHECK(a.w * a.h + b.w * b.h == area.w * area.h && a.x == area.x && a.y == area.y);
        CHECK(a.w == area.w ? a.h >= 11 && b.h >= 11 && b.y == a.y + a.h : a.w >= 11 && b.w >= 11 && b.x == a.x + a.w);
    }
}

void walks()
{
    Rng rng(5);
    Point last{5, 5};
    int visits = 0;
    randomWalk(last, 500, rng, [](Point p) { return p.x >= 0 && p.y >= 0 && p.x < 10 && p.y < 10; }, [&](Point p) {
        CHECK(distance2(p, last) == 1 && p.x >= 0 && p.x < 10);
        last = p;
        ++visits;
    });
    CHECK(visits > 300 && visits <= 500);
    randomWalk({0, 0}, 50, rng, [](Point) { return false; }, [](Point) { CHECK(false); });
}

} // namespace

int main()
{
    masks();
    floods();
    paths();
    reliefs();
    regions();
    walks();
    return failures ? 1 : 0;
}
