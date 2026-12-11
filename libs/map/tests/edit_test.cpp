// Changes by hand of the structure of a map, and its anomalies.
#include "dg/map/Anomaly.hpp"
#include "dg/map/Edit.hpp"

#include "check.hpp"
#include "sample.hpp"

#include <algorithm>

using namespace dg;

namespace {

bool has(const std::vector<Anomaly>& anomalies, Anomaly::Kind kind, int id)
{
    return std::any_of(anomalies.begin(), anomalies.end(), [&](const Anomaly& a) { return a.kind == kind && a.id == id; });
}

// What derives from the cells agrees with them.
bool sound(const Map& m)
{
    bool ok = true;
    for (const Room& r : m.rooms) {
        ok = ok && !r.cells.empty() && m.roomAt(r.center.x, r.center.y) == r.id;
        for (const Point p : r.cells)
            ok = ok && m.roomAt(p.x, p.y) == r.id && m.at(p.x, p.y) == Cell::Room;
        ok = ok && static_cast<std::size_t>(std::count(m.roomIds.begin(), m.roomIds.end(), r.id)) == r.cells.size();
    }
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x)
            ok = ok && (m.at(x, y) == Cell::Room) == (m.roomAt(x, y) >= 0) && (m.isFloor(x, y) || !m.water[{x, y}]);
    const std::string json = toJson(m);
    return ok && toJson(parseMap(json).map) == json;
}

void walls()
{
    Map m = sampleMap();
    CHECK(isWall(m, {0, 0}));   // on a corner of a room
    CHECK(isWall(m, {5, 3}));   // along the corridor
    CHECK(!isWall(m, {2, 2}));  // a floor
    CHECK(!isWall(m, {7, 0}));  // deep rock

    // Building a wall turns the floor into rock...
    Changes c;
    CHECK(setRock(m, {2, 2}, c));
    CHECK(!m.isFloor(2, 2) && m.roomAt(2, 2) == -1 && isWall(m, {2, 2}));
    CHECK(c.rooms.contains(3) && (c.cells == Rect{2, 2, 1, 1}));
    CHECK(!setRock(m, {2, 2}, c)); // already rock
    // ...and removing it gives it back to the room beside it.
    CHECK(removeWall(m, {2, 2}, c));
    CHECK(m.roomAt(2, 2) == 3);
    CHECK(!removeWall(m, {7, 0}, c)); // not a wall
    CHECK(!removeWall(m, {2, 2}, c)); // a floor
    // Along the corridor, it becomes corridor, with its smoothness.
    m.smoothness[{6, 4}] = 1;
    CHECK(removeWall(m, {6, 3}, c));
    CHECK(m.at(6, 3) == Cell::Corridor && m.roomAt(6, 3) == -1 && m.smoothness[{6, 3}] == 1);
    tidy(m, c);
    CHECK(sound(m));
}

void openings()
{
    Map m = sampleMap();
    // The rooms are four cells apart at row 2: too thick, unless allowed.
    CHECK(openingAt(m, {5, 2}).empty());
    CHECK((openingAt(m, {5, 2}, 4) == std::vector<Point>{{5, 2}, {6, 2}, {7, 2}, {8, 2}}));
    CHECK(openingAt(m, {7, 0}).empty()); // no floor beside it
    CHECK(openingAt(m, {2, 2}).empty()); // a floor
    CHECK(openingAt(m, {6, 5}).empty()); // leads to the edge of the map only
    // A wall built across the corridor.
    Changes c;
    setRock(m, {6, 4}, c);
    CHECK((openingAt(m, {6, 4}) == std::vector<Point>{{6, 4}}));
}

void floors()
{
    Map m = sampleMap();
    Changes c;
    // A new room, in the rock.
    const int id = addRoom(m, Role::Crypt, Shape::Rectangle);
    CHECK(id == 8); // above every id in use
    for (int x = 6; x < 8; ++x)
        for (int y = 0; y < 2; ++y)
            CHECK(setFloor(m, {x, y}, id, 0, c));
    CHECK(!setFloor(m, {6, 0}, id, 0, c)); // already
    CHECK(!setFloor(m, {-1, 0}, id, 0, c)); // outside
    tidy(m, c);
    const Room* r = m.findRoom(id);
    CHECK(r && (r->bounds == Rect{6, 0, 2, 2}) && r->cells.size() == 4 && r->shape == Shape::Rectangle && r->role == Role::Crypt);
    // Grown on one side, it is no rectangle any more.
    c = {};
    CHECK(setFloor(m, {8, 0}, id, 0, c));
    tidy(m, c);
    CHECK(m.findRoom(id)->shape == Shape::Composite && m.findRoom(id)->bounds.w == 3);
    CHECK(sound(m));

    // Water only on floors.
    c = {};
    CHECK(setWater(m, {2, 2}, true, c) && m.water[{2, 2}]);
    CHECK(!setWater(m, {0, 0}, true, c) && !m.water[{0, 0}]);
    CHECK(setWater(m, {6, 4}, true, c)); // a flooded corridor
    CHECK(setSmoothness(m, {2, 2}, 2, c) && m.smoothness[{2, 2}] == 2);
    CHECK(!setSmoothness(m, {0, 0}, 2, c));
    tidy(m, c);
    CHECK(sound(m));
    const Map back = parseMap(toJson(m)).map;
    CHECK(back.water == m.water && back.cells == m.cells);
    CHECK(toJson(sampleMap()).find("\"=\"") == std::string::npos); // only in the maps with flooded corridors
    CHECK(toJson(m).find("\"=\"") != std::string::npos);
}

void removals()
{
    Map m = sampleMap();
    Changes c;
    // A whole room disappears, with the ends of the corridor leading to it.
    for (const Point p : m.findRoom(7)->cells)
        setRock(m, p, c);
    tidy(m, c);
    CHECK(!m.findRoom(7) && m.rooms.size() == 1);
    CHECK(m.corridors.size() == 1 && m.corridors[0].to == -1 && m.corridors[0].from == 3);
    CHECK(m.findRoom(3)->degree == 1);
    // Its path has lost the cell in the room.
    CHECK(m.corridors[0].path.back() == (Point{8, 4}));
    // An id is never given again.
    CHECK(addRoom(m, Role::Hall, Shape::Rectangle) == 8);
    CHECK(sound(m) == false); // a room without cells, until tidy()
    c = {};
    c.rooms.insert(8);
    tidy(m, c);
    CHECK(!m.findRoom(8) && sound(m));

    // A door is kept as long as a cell of it remains.
    Map n = sampleMap();
    c = {};
    Door wide{{5, 4}, 1, false, false, 0};
    const int door = addDoor(n, wide, c);
    CHECK(door == 5 && n.doors.size() == 2);
    c = {};
    setRock(n, {5, 4}, c);
    tidy(n, c);
    CHECK(n.doors.empty());
    // A corridor without any floor left disappears.
    c = {};
    for (int x = 3; x < 10; ++x)
        setRock(n, {x, 4}, c);
    tidy(n, c);
    CHECK(n.corridors.empty() && n.findRoom(3)->degree == 0);
    CHECK(sound(n));
}

void doors()
{
    Map m = sampleMap();
    // In the corridor, the door closes it across.
    Door d = fitDoor(m, {6, 4}, true);
    CHECK((d.pos == Point{6, 4}) && d.span == 1 && !d.alongX && d.iron);
    // In a room, it spreads as far as the walls if that is close enough.
    d = fitDoor(m, {2, 3}, false);
    CHECK(d.span == 4 && d.alongX && (d.pos == Point{1, 3}));
    // Too wide: a single cell.
    d = fitDoor(m, {2, 3}, false, 3);
    CHECK(d.span == 1);

    Changes c;
    const int id = addDoor(m, fitDoor(m, {7, 4}, false), c);
    CHECK(doorAt(m, {7, 4}) && doorAt(m, {7, 4})->id == id && !doorAt(m, {6, 4}));
    Door changed = *m.findDoor(id);
    changed.iron = true;
    CHECK(changeDoor(m, changed, c) && m.findDoor(id)->iron);
    CHECK(!changeDoor(m, changed, c));
    CHECK(removeDoor(m, id, c) && !m.findDoor(id) && !removeDoor(m, id, c));
    CHECK(c.doors);
    // Ids are never given twice.
    CHECK(addDoor(m, d, c) == id + 1);
    CHECK((cellsOf({{1, 3}, 3, true, false, 0}) == std::vector<Point>{{1, 3}, {2, 3}, {3, 3}}));
    CHECK((boundsOf({{1, 3}, 3, false, false, 0}) == Rect{1, 3, 1, 3}));
}

void corridors()
{
    Map m = sampleMap();
    Changes c;
    std::vector<Point> path;
    for (int y = 1; y < 4; ++y) {
        path.push_back({6, y});
        setFloor(m, {6, y}, -1, 0, c);
    }
    const int id = addCorridor(m, path, 1, c);
    CHECK(id == 3 && m.findCorridor(id)->from == -1 && m.findCorridor(id)->to == -1);
    tidy(m, c);
    CHECK(sound(m));
    // Its ends lead to the rooms they touch.
    const int other = addCorridor(m, {{7, 4}, {8, 4}}, 2, c);
    CHECK(m.findCorridor(other)->from == -1 && m.findCorridor(other)->to == 7 && m.findCorridor(other)->width == 2);
    tidy(m, c);
    CHECK(m.findRoom(7)->degree == 2);
    CHECK(roomNear(m, {0, 3}) == 3 && roomNear(m, {2, 2}) == 3 && roomNear(m, {7, 1}) == -1);
}

// A corridor walled up, opened, cut again, then removed: its path, its ends and
// the degree of its rooms follow the cells, and no anomaly comes of it.
void cuts()
{
    Map m = sampleMap(); // corridor 2, from room 3 to room 7, along y = 4
    const auto broken = [&] {
        const std::vector<Anomaly> found = findMapAnomalies(m);
        return std::any_of(found.begin(), found.end(), [](const Anomaly& a) {
            return a.kind == Anomaly::Kind::BrokenCorridor || a.kind == Anomaly::Kind::CorridorInRock;
        });
    };
    const auto ends = [&](int id) {
        const Corridor* c = m.findCorridor(id);
        return c ? std::pair{std::min(c->from, c->to), std::max(c->from, c->to)} : std::pair{-2, -2};
    };
    for (int round = 0; round < 2; ++round) {
        Changes c;
        setRock(m, {6, 4}, c);
        tidy(m, c);
        // The piece with most corridor floor keeps the id; both lead nowhere on the cut side.
        CHECK(m.corridors.size() == 2 && ends(2) == std::pair{-1, 7});
        const int piece = m.corridors.back().id;
        CHECK(piece == 3 + round && ends(piece) == std::pair{-1, 3}); // never the same id twice
        CHECK(m.findRoom(3)->degree == 1 && m.findRoom(7)->degree == 1);
        CHECK(!broken() && sound(m));
        // Opened again: the same corridor.
        c = {};
        removeWall(m, {6, 4}, c);
        CHECK(m.at(6, 4) == Cell::Corridor);
        tidy(m, c);
        CHECK(m.corridors.size() == 1 && ends(2) == std::pair{3, 7} && m.findCorridor(2)->path.size() == 7);
        CHECK(!m.findCorridor(piece) && m.findCorridor(2)->cutFrom == -1);
        CHECK(!broken() && sound(m));
    }
    // Shortened from the boss's side: a dead end from the entrance.
    Changes c;
    setRock(m, {8, 4}, c);
    setRock(m, {7, 4}, c);
    tidy(m, c);
    CHECK(m.corridors.size() == 1 && ends(2) == std::pair{-1, 3} && m.findRoom(7)->degree == 0 && !broken());
    // Removed altogether: nothing is left of it, not even its door.
    c = {};
    setRock(m, {5, 4}, c);
    setRock(m, {6, 4}, c);
    tidy(m, c);
    CHECK(m.corridors.empty() && m.doors.empty() && m.findRoom(3)->degree == 0 && !broken() && sound(m));
}

void growth()
{
    Map m = sampleMap();
    const Map before = m;
    CHECK((growToHold(m, {2, 2, 3, 3}, 1) == Point{0, 0}) && m.cells == before.cells);
    const Point shift = growToHold(m, {-4, 3, 2, 2}, 3);
    CHECK((shift == Point{7, 0}) && m.width() == 21 && m.height() == 8);
    CHECK(m.at(1 + 7, 1) == Cell::Room && m.roomAt(1 + 7, 1) == 3 && m.water[{10 + 7, 3}]);
    const Point center = before.findRoom(3)->center;
    CHECK((m.findRoom(3)->bounds == Rect{8, 1, 4, 5}) && (m.findRoom(3)->center == Point{center.x + 7, center.y}));
    CHECK((m.corridors[0].path[0] == Point{10, 4}) && (m.doors[0].pos == Point{12, 4}));
    growToHold(m, {0, 0, 30, 9}, 0);
    CHECK(m.width() == 30 && m.height() == 9);
    CHECK(sound(m));
}

void anomalies()
{
    Map m = sampleMap();
    CHECK(findMapAnomalies(m).empty());
    Changes c;
    // A room cut in two.
    for (int y = 1; y < 6; ++y)
        setRock(m, {3, y}, c);
    tidy(m, c);
    std::vector<Anomaly> found = findMapAnomalies(m);
    CHECK(has(found, Anomaly::Kind::SplitRoom, 3));
    const auto split = std::find_if(found.begin(), found.end(), [](const Anomaly& a) { return a.kind == Anomaly::Kind::SplitRoom; });
    CHECK(split->area && (*split->area == Rect{4, 1, 1, 5}));
    // A door in the open, and one in the rock.
    c = {};
    const int open = addDoor(m, {{1, 2}, 1, true, false, 0}, c);
    m.doors.push_back({{7, 0}, 1, true, false, 40});
    m.doors.push_back({{1, 2}, 1, true, false, 41});
    found = findMapAnomalies(m);
    CHECK(has(found, Anomaly::Kind::OpenDoor, open));
    CHECK(has(found, Anomaly::Kind::DoorInRock, 40));
    CHECK(has(found, Anomaly::Kind::DoorsOverlap, 41));
    CHECK(!has(found, Anomaly::Kind::OpenDoor, 4)); // the door of the corridor
    // A broken corridor, and one through the rock.
    m.corridors[0].path.erase(m.corridors[0].path.begin() + 3);
    m.corridors.push_back({-1, 99, 1, {{7, 0}}, 12});
    found = findMapAnomalies(m);
    CHECK(has(found, Anomaly::Kind::BrokenCorridor, 2));
    CHECK(has(found, Anomaly::Kind::CorridorInRock, 12));
    CHECK(has(found, Anomaly::Kind::MissingRoom, 12));
    // Stray cells.
    m.cells[{7, 0}] = Cell::Room;
    m.roomIds[{6, 4}] = 3;
    found = findMapAnomalies(m);
    CHECK(std::count_if(found.begin(), found.end(), [](const Anomaly& a) { return a.kind == Anomaly::Kind::StrayCell; }) == 2);
    for (const Anomaly& a : found)
        CHECK(!a.reason.empty() && a.area);
}

} // namespace

int main()
{
    walls();
    openings();
    floors();
    removals();
    doors();
    corridors();
    cuts();
    growth();
    anomalies();
    return failures ? 1 : 0;
}
