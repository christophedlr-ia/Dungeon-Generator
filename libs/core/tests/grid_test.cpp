#include "dg/core/Grid.hpp"

#include "check.hpp"

#include <cstdint>
#include <string>

using namespace dg;

int main()
{
    const Grid<int> none;
    CHECK(none.width() == 0 && none.height() == 0 && none.size() == 0);
    CHECK(!none.inside(0, 0) && none.at(0, 0, 7) == 7);

    Grid<int> g(4, 3, 5);
    CHECK(g.width() == 4 && g.height() == 3 && g.size() == 12);
    CHECK(g.at(0, 0) == 5 && g.at(3, 2) == 5);

    // Every side of the grid.
    CHECK(g.inside(0, 0) && g.inside(3, 2));
    CHECK(!g.inside(-1, 0) && !g.inside(0, -1) && !g.inside(4, 0) && !g.inside(0, 3));
    CHECK(g.at(-1, 0) == 0 && g.at(4, 0) == 0 && g.at(0, -1, 9) == 9 && g.at(0, 3, 9) == 9);

    // Rows first, and index() and point() undo each other.
    CHECK(g.index(0, 0) == 0 && g.index(3, 0) == 3 && g.index(0, 1) == 4 && g.index(3, 2) == 11);
    for (std::size_t i = 0; i < g.size(); ++i) {
        const Point p = g.point(i);
        CHECK(g.inside(p.x, p.y) && g.index(p.x, p.y) == i);
    }

    g.set(1, 2, 8);
    CHECK(g.at(1, 2) == 8 && g[{1, 2}] == 8 && g[g.index(1, 2)] == 8);
    g[{2, 1}] = 6;
    CHECK(g.at(2, 1) == 6);

    // Writing outside must not wrap onto another row.
    const Grid<int> before = g;
    g.set(-1, 1, 99);
    g.set(4, 0, 99);
    g.set(0, 3, 99);
    CHECK(g == before);

    // A box may overflow.
    Grid<std::uint8_t> m(4, 3);
    m.fill(2, 1, 10, 10, 1);
    int sum = 0;
    for (const auto v : m)
        sum += v;
    CHECK(sum == 4 && m.at(2, 1) == 1 && m.at(3, 2) == 1 && m.at(1, 1) == 0 && m.at(2, 0) == 0);
    m.fill(0, 0, 0, 3, 1);
    m.fill(-5, -5, 3, 3, 1);
    CHECK(m.at(0, 0) == 0);

    // Copies are independent, and the size counts as well as the content.
    Grid<std::string> a(2, 1, "x"), b = a;
    b[{0, 0}] = "y";
    CHECK(a != b && a.at(0, 0) == "x");
    CHECK(Grid<int>(2, 3) != Grid<int>(3, 2));

    bool refused = false;
    try {
        Grid<int>(-1, 3);
    } catch (const std::invalid_argument&) {
        refused = true;
    }
    CHECK(refused);

    return failures ? 1 : 0;
}
