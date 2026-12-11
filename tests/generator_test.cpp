// Checks, over many seeds, what every dungeon must guarantee.
#include "dg/core/Rng.hpp"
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

void hybrids()
{
    // --- Codes ---
    const Seed current{Algorithm::Wave, DungeonSize::Small, "X"};
    const auto code = [&](const char* text) { return Seed::parse(text, current).code(); };
    check(code("g+cpbm-abc") == "G+BMCP-ABC", "G+CPBM-ABC", "the parts must be put in order");
    check(code("M+BPBG-A") == "M+BG-A", "M+BPBG-A", "an algorithm is used only once");
    check(code("M+BP-A-B") == "M+BP-A-B", "M+BP-A-B", "the text may have a dash");
    for (const char* text : {"M+-ABC", "M+B-ABC", "M+BZ-ABC", "Z+BP-ABC", "M+BP-", "+", "M+"})
        check(!Seed::parse(text, current).hybrid(), text, "this is not a hybrid");
    Seed mixed = Seed::parse("M+BPCG-ABC", current);
    check(Seed::parse("HELLO", mixed).code() == "M+BPCG-HELLO", "HELLO", "a bare seed keeps the parts");
    check(Seed::parse("DM-ABC", mixed).code() == "DM-ABC", "DM-ABC", "a plain code drops the parts");
    Seed all{Algorithm::Partition, DungeonSize::Medium, std::string(Seed::MaxTextLength, 'X')};
    for (int a = 0; a < AlgorithmCount; ++a)
        all.setPart(static_cast<Algorithm>(a), DungeonSize::Large);
    check(all.code().size() == Seed::MaxCodeLength && Seed::parse(all.code(), current).code() == all.code(), all.code(), "the longest code must read back");

    // --- Dungeons ---
    std::size_t largest = 0;
    const auto verify = [&](const Seed& seed, bool twice) {
        const Dungeon d = generate(seed);
        const std::string name = seed.code();
        check(connected(d), name, "every floor cell must be reachable");
        check(d.rooms.size() >= 4 * seed.parts.size(), name, "too few rooms");
        for (const Role role : {Role::Entrance, Role::Boss})
            check(std::count_if(d.rooms.begin(), d.rooms.end(), [&](const Room& r) { return r.role == role; }) == 1, name, "one entrance and one throne room");
        check(std::any_of(d.rooms.begin(), d.rooms.end(), [](const Room& r) { return r.role == Role::Treasure; }), name, "at least one treasure");
        for (std::size_t i = 0; i < d.rooms.size(); ++i) {
            const Room& r = d.rooms[i];
            check(r.id == static_cast<int>(i) && d.roomAt(r.center.x, r.center.y) == r.id, name, "the rooms must be where they say");
            check(std::all_of(r.cells.begin(), r.cells.end(), [&](Point p) { return d.roomAt(p.x, p.y) == r.id && d.at(p.x, p.y) == Cell::Room; }), name, "the parts must not overlap");
        }
        for (const Corridor& c : d.corridors)
            check(!c.path.empty() && std::all_of(c.path.begin(), c.path.end(), [&](Point p) { return d.isFloor(p.x, p.y); }), name, "corridors must be floors");
        if (twice) {
            const Dungeon e = generate(Seed::parse(name, current));
            check(toJson(d) == toJson(e) && sameDecor(d, e), name, "the code must rebuild the same dungeon");
            check(readsBack(d), name, "the exported map must read back");
        }
        largest = std::max(largest, d.cells.size());
        return d;
    };
    // Every pair, then larger and larger lots.
    for (int a = 0; a < AlgorithmCount; ++a)
        for (int b = a; b < AlgorithmCount; ++b)
            for (int s = 0; s < 3; ++s) {
                Seed seed{Algorithm::Partition, static_cast<DungeonSize>(s), "MIX"};
                seed.setPart(static_cast<Algorithm>(a), static_cast<DungeonSize>((a + s) % 3));
                seed.setPart(static_cast<Algorithm>(b), static_cast<DungeonSize>((b + 2 * s) % 3));
                verify(seed, s == 0);
            }
    Rng rng(42);
    for (int i = 0; i < 25; ++i) {
        Seed seed{Algorithm::Partition, static_cast<DungeonSize>(i % 3), "LOT" + std::to_string(i)};
        for (int n = 3 + i % 4; n > 0; --n) {
            const auto algorithm = static_cast<Algorithm>(rng.range(0, AlgorithmCount - 1));
            seed.setPart(algorithm, static_cast<DungeonSize>(rng.range(0, 2)));
        }
        verify(seed, i < 5);
    }
    verify(all, false);

    // The global size only pulls on the parts.
    const auto cells = [&](const char* text) { return verify(Seed::parse(text, current), false).cells.size(); };
    check(cells("P+BMDM-FIT") < cells("G+BMDM-FIT"), "BMDM-FIT", "the global size must matter");
    check(cells("M+BGDG-FIT") > generate(Seed::parse("BG-FIT", current)).cells.size(), "M+BGDG-FIT", "nothing may be cut");
    check(cells("M+BPDP-FIT") < cells("M+BMDM-FIT") && cells("M+BMDM-FIT") < cells("M+BGDG-FIT"), "FIT", "the sizes must matter");
    std::printf("hybrids: up to %zu cells\n", largest);
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc == 3 && std::strcmp(argv[1], "--show") == 0) {
        const Dungeon d = generate(Seed::parse(argv[2], {}));
        std::cout << d.name << '\n' << d.ascii();
        return 0;
    }

    hybrids();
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
