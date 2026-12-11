#include "dg/ui/Trace.hpp"

#include "check.hpp"

#include <cstdlib>

using namespace dg;

namespace {

// Each beside the previous one, from a to b.
bool walkable(const std::vector<Point>& cells, Point a, Point b)
{
    if (cells.empty() || !(cells.front() == a) || !(cells.back() == b))
        return false;
    for (std::size_t i = 1; i < cells.size(); ++i)
        if (std::abs(cells[i].x - cells[i - 1].x) + std::abs(cells[i].y - cells[i - 1].y) != 1)
            return false;
    return true;
}

} // namespace

int main()
{
    CHECK((cellsBetween({2, 3}, {2, 3}) == std::vector<Point>{{2, 3}}));
    CHECK((cellsBetween({0, 0}, {3, 0}) == std::vector<Point>{{0, 0}, {1, 0}, {2, 0}, {3, 0}}));
    CHECK((cellsBetween({0, 0}, {0, -2}) == std::vector<Point>{{0, 0}, {0, -1}, {0, -2}}));
    for (const Point b : {Point{5, 2}, Point{-4, 7}, Point{3, 3}, Point{-6, -1}, Point{1, -9}, Point{12, 5}}) {
        const std::vector<Point> cells = cellsBetween({0, 0}, b);
        CHECK(walkable(cells, {0, 0}, b));
        CHECK(cells.size() == static_cast<std::size_t>(std::abs(b.x) + std::abs(b.y) + 1)); // the shortest way
        // Close to the straight line.
        for (const Point p : cells)
            CHECK(std::abs(p.x * b.y - p.y * b.x) <= std::abs(b.x) + std::abs(b.y));
    }

    Trace t;
    CHECK(!t.active() && t.cells().empty());
    t.extend({4, 4}); // not begun
    CHECK(t.cells().empty());
    t.begin({1, 1});
    t.extend({1, 1});
    t.extend({4, 1}); // fast: the cells between are there
    t.extend({4, 3});
    t.extend({2, 1}); // back over cells already there: once each
    CHECK(t.active());
    CHECK((t.cells() == std::vector<Point>{{1, 1}, {2, 1}, {3, 1}, {4, 1}, {4, 2}, {4, 3}, {3, 3}, {3, 2}, {2, 2}}));
    CHECK(t.cells().size() == 9 && (t.cells()[3] == Point{4, 1}));
    t.clear();
    CHECK(!t.active() && t.cells().empty());
    return failures ? 1 : 0;
}
