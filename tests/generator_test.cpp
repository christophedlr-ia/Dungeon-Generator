// Checks, over many seeds, what every dungeon must guarantee.
#include "dg/map/MapFile.hpp"
#include "gen/Generator.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <set>

using namespace dg;

namespace {

int failures = 0;

void check(bool ok, const std::string& seed, const char* what)
{
    if (!ok) {
        ++failures;
        std::cerr << "FAIL [" << seed << "] " << what << '\n';
    }
}

bool connected(const Dungeon& d)
{
    const auto start = std::find_if(d.cells.begin(), d.cells.end(), [](Cell c) { return c != Cell::Rock; });
    if (start == d.cells.end())
        return false;
    std::vector<bool> seen(d.cells.size(), false);
    const int first = static_cast<int>(start - d.cells.begin());
    std::vector<Point> queue{{first % d.width(), first / d.width()}};
    seen[static_cast<std::size_t>(first)] = true;
    for (std::size_t i = 0; i < queue.size(); ++i)
        for (const Point dir : Directions) {
            const Point n{queue[i].x + dir.x, queue[i].y + dir.y};
            if (d.isFloor(n.x, n.y) && !seen[d.index(n.x, n.y)]) {
                seen[d.index(n.x, n.y)] = true;
                queue.push_back(n);
            }
        }
    return static_cast<std::ptrdiff_t>(queue.size()) == std::count_if(d.cells.begin(), d.cells.end(), [](Cell c) { return c != Cell::Rock; });
}

bool sameDecor(const Dungeon& a, const Dungeon& b)
{
    return std::equal(a.props.begin(), a.props.end(), b.props.begin(), b.props.end(),
        [](const Prop& p, const Prop& q) { return p.kind == q.kind && p.x == q.x && p.y == q.y && p.size == q.size && p.angle == q.angle && p.variant == q.variant; })
        && std::equal(a.lights.begin(), a.lights.end(), b.lights.begin(), b.lights.end(),
            [](const Light& p, const Light& q) { return p.x == q.x && p.y == q.y && p.radius == q.radius; });
}

bool readsBack(const Dungeon& d)
{
    const std::string json = toJson(d);
    const Map m = parseMap(json).map;
    return toJson(m) == json && m.cells == d.cells && m.roomIds == d.roomIds && m.smoothness == d.smoothness && m.water == d.water;
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc == 3 && std::strcmp(argv[1], "--show") == 0) {
        const Dungeon d = generate(Seed::parse(argv[2], {}));
        std::cout << d.name << '\n' << d.ascii();
        return 0;
    }

    std::set<Shape> shapes;
    std::set<int> widths;
    for (int a = 0; a < AlgorithmCount; ++a)
        for (int s = 0; s < 3; ++s) {
            std::size_t fewest = 1000, most = 0, doors = 0;
            const int runs = s == 2 ? 25 : 80;
            for (int i = 0; i < runs; ++i) {
                const Seed seed{static_cast<Algorithm>(a), static_cast<DungeonSize>(s), "TEST" + std::to_string(i)};
                const std::string code = seed.code();
                const Dungeon d = generate(seed), e = generate(Seed::parse(code, {}));
                check(d.ascii() == e.ascii() && d.name == e.name && sameDecor(d, e) && (i >= 5 || toJson(d) == toJson(e)), code, "the code must rebuild the same dungeon");
                if (i < 5)
                    check(readsBack(d), code, "the exported map must read back");
                check(d.rooms.size() >= 4, code, "too few rooms");
                check(connected(d), code, "every floor cell must be reachable");
                const auto roleCount = [&](Role r) { return std::count_if(d.rooms.begin(), d.rooms.end(), [&](const Room& room) { return room.role == r; }); };
                check(roleCount(Role::Entrance) == 1 && roleCount(Role::Boss) == 1, code, "one entrance and one throne room");
                check(roleCount(Role::Treasure) >= 1, code, "at least one treasure");
                for (const Room& r : d.rooms)
                    shapes.insert(r.shape);
                for (const Corridor& c : d.corridors) {
                    check(!c.path.empty(), code, "corridor without path");
                    widths.insert(c.width);
                }
                fewest = std::min(fewest, d.rooms.size());
                most = std::max(most, d.rooms.size());
                doors += d.doors.size();
            }
            std::printf("%-10s %-6s rooms %zu-%zu, %.1f doors\n", label(static_cast<Algorithm>(a)), label(static_cast<DungeonSize>(s)), fewest, most,
                static_cast<double>(doors) / runs);
        }
    check(shapes.size() == ShapeCount, "all", "every shape must show up");
    check(widths == std::set<int>{1, 2, 3}, "all", "every corridor width must show up");
    check(generate({Algorithm::Scatter, DungeonSize::Small, "A"}).ascii() != generate({Algorithm::Scatter, DungeonSize::Small, "B"}).ascii(), "A/B", "different seeds must differ");
    std::printf("%s\n", failures ? "FAILED" : "OK");
    return failures ? 1 : 0;
}
