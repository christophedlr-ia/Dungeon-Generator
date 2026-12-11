// Checks the portions set by hand on a map.
#include "dg/algo/Path.hpp"
#include "dg/map/MapFile.hpp"
#include "gen/Element.hpp"
#include "gen/Generator.hpp"
#include "gen/Portion.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <utility>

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
        check(c.id == static_cast<int>(i) && (c.from < 0 || d.findRoom(c.from)) && (c.to < 0 || d.findRoom(c.to)), about, "corridors must link rooms");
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
    check(pieces(d) == 3 && count(d, Role::Entrance) == 1 && count(d, Role::Boss) == 1 && d.additions == 3, "blank", "three portions");
    sound(d, "blank");
}

void rooms()
{
    for (int r = 0; r < RoleCount; ++r)
        for (int s = 0; s < ShapeCount; ++s)
            for (const auto& [w, h] : {std::pair{3, 3}, {3, 12}, {5, 5}, {6, 9}, {7, 7}, {9, 7}, {17, 8}, {40, 40}}) {
                const auto shape = static_cast<Shape>(s);
                RoomRequest request{static_cast<Role>(r), shape, w, h, 0, false, "R"};
                const Dungeon d = generateRoom(request);
                const std::string about = std::string(id(request.role)) + ' ' + id(shape) + ' ' + std::to_string(w) + 'x' + std::to_string(h);
                check(d.rooms.size() == 1 && d.corridors.empty() && d.doors.empty() && pieces(d) == 1, about, "there must be a single room");
                sound(d, about);
                const Room& room = d.rooms.front();
                check(room.role == request.role && (room.shape == shape || std::min(w, h) < 9), about, "wrong kind of room");
                check(room.bounds.w <= w && room.bounds.h <= h, about, "the room must not be larger than wanted");
                if (shape == Shape::Rectangle || shape == Shape::Octagon || shape == Shape::Corner || shape == Shape::Tee || shape == Shape::Cross)
                    check(room.bounds.w == w && room.bounds.h == h, about, "wrong size");
                // Turned, it is still the same.
                request.turns = 1;
                const Dungeon side = generateRoom(request);
                check(side.rooms.front().bounds.w == room.bounds.h && side.rooms.front().bounds.h == room.bounds.w && floors(side) == floors(d), about, "wrong quarter turn");
                request.turns = 2;
                request.mirrored = true;
                const Dungeon flipped = generateRoom(request);
                bool same = flipped.width() == d.width() && flipped.height() == d.height();
                for (int y = 0; y < d.height() && same; ++y)
                    for (int x = 0; x < d.width(); ++x)
                        same = same && d.isFloor(x, y) == flipped.isFloor(x, d.height() - 1 - y); // left-right, then upside down
                check(same, about, "wrong mirror");
            }
}

void corridors()
{
    for (int k = 0; k < CorridorKindCount; ++k)
        for (int s = 0; s < CorridorShapeCount; ++s)
            for (const int length : {1, 2, 5, 12, 80})
                for (int width = 1; width <= MostCorridorWidth; ++width)
                    for (int turns = 0; turns < 4; ++turns) {
                        const CorridorRequest request{static_cast<CorridorKind>(k), static_cast<CorridorShape>(s), length, width, turns, turns == 3, "C"};
                        const Dungeon d = generateCorridor(request);
                        const std::string about = std::string(label(request.shape)) + ' ' + std::to_string(length) + 'x' + std::to_string(width) + " turns " + std::to_string(turns);
                        const bool two = request.shape == CorridorShape::Tee || request.shape == CorridorShape::Cross;
                        check(d.rooms.empty() && d.corridors.size() == (two ? 2 : 1) && pieces(d) == 1, about, "there must be a single corridor");
                        for (const Corridor& c : d.corridors)
                            check(c.from < 0 && c.to < 0 && c.width == width, about, "a corridor must lead nowhere");
                        sound(d, about);
                        if (request.shape == CorridorShape::Straight)
                            check(floors(d) == std::max(length, width) * width && (turns % 2 == 0 ? d.height() : d.width()) == width + 10, about, "wrong size");
                        for (int y = 0; y < d.height(); ++y)
                            for (int x = 0; x < d.width(); ++x)
                                check(!d.isFloor(x, y) || d.smoothness[{x, y}] == k, about, "wrong kind");
                    }
}

// A room, then corridors against it, and another room at their end.
void joining()
{
    const Dungeon room = generateRoom({Role::Hall, Shape::Rectangle, 9, 7, 0, false, "R"});
    const Dungeon corridor = generateCorridor({CorridorKind::Built, CorridorShape::Straight, 6, 2, 0, false, "C"});
    Dungeon d = placePortion(blankDungeon(DungeonSize::Small), corridor, {0, 20});
    check(d.rooms.empty() && d.corridors.size() == 1 && pieces(d) == 1, "alone", "a corridor may be alone");
    sound(d, "alone");

    d = placePortion(blankDungeon(DungeonSize::Small), room, {10, 10}); // floors from (15, 15) to (23, 21)
    check(!fits(d, room, {19, 10}, true) && fits(d, room, {20, 10}, true), "rooms", "two rooms need a wall between them");
    check(!fits(d, corridor, {18, 12}, true) && fits(d, corridor, {19, 12}, true) && !fits(d, corridor, {19, 12}), "touch", "a corridor may touch a room");
    d = placePortion(d, corridor, {19, 12}); // floors from (24, 17)
    check(pieces(d) == 1 && d.corridors.back().from == -1, "touch", "what touches is joined by the designer alone");
    sound(d, "touch");
    d = placePortion(d, room, {25, 10});
    check(pieces(d) == 1 && d.rooms.size() == 2, "touch", "a corridor opens onto both rooms");
    // Up against the wall where the torches hang.
    const Dungeon up = generateCorridor({CorridorKind::Built, CorridorShape::Straight, 6, 5, 1, false, "U"});
    d = placePortion(d, up, {12, 4}); // floors down to (21, 14)
    check(pieces(d) == 1, "torches", "the corridor must touch the room");
    for (const Prop& p : d.props)
        check((p.kind != PropKind::Torch && p.kind != PropKind::Banner) || !d.isFloor(static_cast<int>(p.x), static_cast<int>(p.y)), "torches", "nothing may hang over a floor");
    sound(d, "torches");
    check(d.additions == 4, "torches", "four additions");
}

} // namespace

int main()
{
    portions();
    placing();
    rooms();
    corridors();
    joining();
    std::cout << (failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
