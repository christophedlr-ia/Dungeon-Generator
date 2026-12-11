// Checks the portions set by hand on a map.
#include "dg/algo/Path.hpp"
#include "dg/map/MapFile.hpp"
#include "gen/Generator.hpp"
#include "gen/Portion.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace dg;

namespace {

int failures = 0;

void check(bool ok, const std::string& about, const char* what)
{
    if (!ok) {
        ++failures;
        std::cerr << "FAIL [" << about << "] " << what << '\n';
    }
}

std::ptrdiff_t floors(const Map& m)
{
    return std::count_if(m.cells.begin(), m.cells.end(), [](Cell c) { return c != Cell::Rock; });
}

// Number of pieces which cannot be walked to from one another.
int pieces(const Map& m)
{
    int out = 0;
    Grid<std::uint8_t> seen(m.width(), m.height());
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x)
            if (m.isFloor(x, y) && !seen[{x, y}]) {
                ++out;
                for (const Point p : flood(m.width(), m.height(), {x, y}, [&](Point q) { return m.isFloor(q.x, q.y); }).order)
                    seen[p] = 1;
            }
    return out;
}

int count(const Map& m, Role role)
{
    return static_cast<int>(std::count_if(m.rooms.begin(), m.rooms.end(), [&](const Room& r) { return r.role == role; }));
}

void sound(const Dungeon& d, const std::string& about)
{
    for (std::size_t i = 0; i < d.rooms.size(); ++i) {
        const Room& r = d.rooms[i];
        check(r.id == static_cast<int>(i) && d.roomAt(r.center.x, r.center.y) == r.id, about, "the rooms must be where they say");
        check(std::all_of(r.cells.begin(), r.cells.end(), [&](Point p) { return d.roomAt(p.x, p.y) == r.id; }), about, "the cells must be those of the room");
    }
    for (std::size_t i = 0; i < d.corridors.size(); ++i) {
        const Corridor& c = d.corridors[i];
        check(c.id == static_cast<int>(i) && d.findRoom(c.from) && d.findRoom(c.to), about, "corridors must link rooms");
        check(std::all_of(c.path.begin(), c.path.end(), [&](Point p) { return d.isFloor(p.x, p.y); }), about, "corridors must be floors");
    }
    for (std::size_t i = 0; i < d.doors.size(); ++i)
        check(d.doors[i].id == static_cast<int>(i) && d.isFloor(d.doors[i].pos.x, d.doors[i].pos.y), about, "doors must be on floors");
    for (const Prop& p : d.props)
        check(d.inside(static_cast<int>(p.x), static_cast<int>(p.y)), about, "props must be on the map");
    const std::string json = toJson(d);
    check(toJson(parseMap(json).map) == json, about, "the map must read back");
}

void portions()
{
    for (int a = 0; a < AlgorithmCount; ++a) {
        const auto algorithm = static_cast<Algorithm>(a);
        for (int s = 0; s < 3; ++s)
            for (const int rooms : {0, 1, 2, 3, 5, 8, 12, 20}) {
                if (rooms > 0 && !choosesRooms(algorithm))
                    continue;
                const bool fitting = rooms <= (s == 0 ? 5 : s == 1 ? 12 : 20);
                for (int i = 0; i < 6; ++i) {
                    const PortionRequest request{algorithm, static_cast<DungeonSize>(s), rooms, "P" + std::to_string(i), i % 2 == 0, i % 3 == 0};
                    const std::string about = std::string(id(algorithm)) + ' ' + id(request.size) + ' ' + std::to_string(rooms) + ' ' + request.text;
                    const Dungeon d = generatePortion(request);
                    check(pieces(d) == 1, about, "a portion must be in one piece");
                    sound(d, about);
                    check(count(d, Role::Entrance) == (request.entrance ? 1 : 0), about, "wrong number of entrances");
                    check(count(d, Role::Boss) == (request.throne && d.rooms.size() > 1 ? 1 : 0), about, "wrong number of throne rooms");
                    if (rooms > 0 && fitting)
                        check(std::abs(static_cast<int>(d.rooms.size()) - rooms) <= (rooms == 1 && algorithm == Algorithm::Grammar ? 1 : 0), about + " got " + std::to_string(d.rooms.size()), "wrong number of rooms");
                    for (int x = 0; x < d.width(); ++x)
                        check(!d.isFloor(x, 4) && !d.isFloor(x, d.height() - 5), about, "there must be rock around");
                    if (i == 0)
                        check(toJson(d) == toJson(generatePortion(request)), about, "the same request must give the same portion");
                }
            }
    }
}

void placing()
{
    const Dungeon map = generate(Seed::parse("BM-ABC", {}));
    const Dungeon portion = generatePortion({Algorithm::Cavern, DungeonSize::Small, 0, "A", false, false});
    check(!fits(map, portion, {20, 10}), "over", "a portion must not overlap the map");
    const Point right{map.width() + 10, 3}, left{-portion.width() - 4, -7};
    check(fits(map, portion, right) && fits(map, portion, left), "beside", "there is room beside the map");

    for (const Point at : {right, left}) {
        const Dungeon d = placePortion(map, portion, at);
        const Rect bounds = extended(map, portion, at);
        const Point shift{-bounds.x, -bounds.y};
        check(d.width() == bounds.w && d.height() == bounds.h, "grow", "the map must grow");
        check(floors(d) == floors(map) + floors(portion), "grow", "nothing may be lost nor dug");
        check(pieces(d) == 2, "grow", "nothing must be joined");
        sound(d, "grow");
        for (std::size_t i = 0; i < map.rooms.size(); ++i) {
            const Point before = map.rooms[i].center, after = d.rooms[i].center;
            check(after.x == before.x + shift.x && after.y == before.y + shift.y && d.rooms[i].role == map.rooms[i].role, "grow", "the former rooms must stay the first ones");
        }
        check(d.props.size() == map.props.size() + portion.props.size() && d.lights.size() == map.lights.size() + portion.lights.size(), "grow", "the decor must follow");
        check(d.origin.code == "BM-ABC*" && d.origin.algorithm == "partition+manual" && d.name == map.name, "grow", "wrong origin");
    }

    // Portion by portion, out of nothing.
    Dungeon d = blankDungeon(DungeonSize::Small);
    check(d.rooms.empty() && floors(d) == 0, "blank", "the map must be blank");
    check(toJson(parseMap(toJson(d)).map) == toJson(d), "blank", "a blank map must read back");
    const Dungeon first = generatePortion({Algorithm::Grammar, DungeonSize::Small, 6, "A"});
    d = placePortion(d, first, {2, 1});
    check(d.name == first.name && d.origin.code == "MANUEL" && pieces(d) == 1, "blank", "the first portion names the dungeon");
    // Against one another: at least one cell of wall between them.
    Point at{-30, 0};
    while (!fits(d, portion, at))
        --at.x;
    check(!fits(d, portion, {at.x + 1, at.y}), "touch", "as close as possible");
    d = placePortion(d, portion, at);
    d = placePortion(d, portion, {0, d.height()});
    check(pieces(d) == 3 && count(d, Role::Entrance) == 1 && count(d, Role::Boss) == 1 && d.portions == 3, "blank", "three portions");
    sound(d, "blank");
}

} // namespace

int main()
{
    portions();
    placing();
    std::cout << (failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
