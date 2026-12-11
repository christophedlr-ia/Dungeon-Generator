// Checks the changes by hand of the structure, on generated dungeons and on
// maps built from nothing.
#include "dg/algo/Path.hpp"
#include "dg/map/Anomaly.hpp"
#include "dg/map/MapFile.hpp"
#include "gen/Edit.hpp"
#include "gen/Element.hpp"
#include "gen/Generator.hpp"
#include "gen/Portion.hpp"

#include <algorithm>
#include <iostream>
#include <set>
#include <string>
#include <tuple>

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

bool has(const Map& m, Anomaly::Kind kind)
{
    const std::vector<Anomaly> found = findMapAnomalies(m);
    return std::any_of(found.begin(), found.end(), [&](const Anomaly& a) { return a.kind == kind; });
}

// The geometry, the rooms, the corridors and what is exported agree.
void sound(const Dungeon& d, const std::string& about)
{
    std::set<int> ids;
    for (const Room& r : d.rooms) {
        check(ids.insert(r.id).second, about, "room ids must be unique");
        check(!r.cells.empty() && d.roomAt(r.center.x, r.center.y) == r.id, about, "the rooms must be where they say");
        check(std::all_of(r.cells.begin(), r.cells.end(), [&](Point p) { return d.roomAt(p.x, p.y) == r.id && d.at(p.x, p.y) == Cell::Room; }), about,
            "the cells must be those of the room");
        check(static_cast<std::size_t>(std::count(d.roomIds.begin(), d.roomIds.end(), r.id)) == r.cells.size(), about, "a room must have all its cells");
        check(r.bounds.x <= r.center.x && r.center.x < r.bounds.x + r.bounds.w && r.bounds.y <= r.center.y && r.center.y < r.bounds.y + r.bounds.h, about, "wrong bounds");
    }
    for (int y = 0; y < d.height(); ++y)
        for (int x = 0; x < d.width(); ++x) {
            check((d.at(x, y) == Cell::Room) == (d.roomAt(x, y) >= 0), about, "room cells and only them belong to rooms");
            check(d.isFloor(x, y) || !d.water[{x, y}], about, "no water in the rock");
        }
    ids.clear();
    for (const Corridor& c : d.corridors) {
        check(ids.insert(c.id).second && !c.path.empty(), about, "corridor ids must be unique");
        check((c.from < 0 || d.findRoom(c.from)) && (c.to < 0 || d.findRoom(c.to)), about, "corridors must lead to rooms which exist");
        check(std::all_of(c.path.begin(), c.path.end(), [&](Point p) { return d.isFloor(p.x, p.y); }), about, "corridors must be floors");
        for (std::size_t i = 1; i < c.path.size(); ++i)
            check(std::abs(c.path[i].x - c.path[i - 1].x) + std::abs(c.path[i].y - c.path[i - 1].y) == 1, about, "corridors must hold together");
    }
    for (const Anomaly::Kind kind : {Anomaly::Kind::BrokenCorridor, Anomaly::Kind::CorridorInRock, Anomaly::Kind::MissingRoom})
        check(!has(d, kind), about, "no edit may leave a corridor out of step with the cells");
    for (const Room& r : d.rooms) {
        int degree = 0;
        for (const Corridor& c : d.corridors)
            degree += (c.from == r.id) + (c.to == r.id);
        check(r.degree == degree, about, "the rooms must know their corridors");
    }
    ids.clear();
    for (const Door& door : d.doors) {
        check(ids.insert(door.id).second, about, "door ids must be unique");
        const std::vector<Point> cells = cellsOf(door);
        check(std::any_of(cells.begin(), cells.end(), [&](Point p) { return d.isFloor(p.x, p.y); }), about, "doors must keep a floor");
    }
    for (const Prop& p : d.props)
        check(d.inside(static_cast<int>(p.x), static_cast<int>(p.y)), about, "props must be on the map");
    const std::string json = toJson(d);
    const Map back = parseMap(json).map;
    check(toJson(back) == json && back.cells == d.cells && back.water == d.water && back.roomIds == d.roomIds, about, "the map must read back");
}

int greatestRoomId(const Map& m)
{
    int out = -1;
    for (const Room& r : m.rooms)
        out = std::max(out, r.id);
    return out;
}

// Every tool, on generated dungeons of every kind.
void generated()
{
    std::vector<std::string> codes;
    for (int a = 0; a < AlgorithmCount; ++a)
        codes.push_back(Seed{static_cast<Algorithm>(a), DungeonSize::Small, "EDIT"}.code());
    codes.push_back("M+BGCP-EDIT");
    for (const std::string& code : codes) {
        const Dungeon original = generate(Seed::parse(code, {}));
        Dungeon d = original;
        const Rect middle{d.width() / 3, d.height() / 3, d.width() / 3, d.height() / 3};

        EditResult r = fillArea(d, middle, Fill::Erase);
        check(r.done() && !r.grown && d.width() == original.width(), code, "erasing must not grow the map");
        check(d.edits == 1 && d.origin.code == original.origin.code + '*', code, "the map must be marked as changed");
        for (int y = middle.y; y < middle.y + middle.h; ++y)
            for (int x = middle.x; x < middle.x + middle.w; ++x)
                check(!d.isFloor(x, y), code, "the area must be rock");
        sound(d, code + " erase");

        // Walls of the same: removed one by one, they give the floor back.
        const auto before = floors(d);
        Stroke stroke{Tool::RemoveWall, {}};
        for (int x = middle.x; x < middle.x + middle.w; ++x)
            stroke.cells.push_back({x, middle.y + middle.h / 2});
        r = applyStroke(d, stroke);
        check(floors(d) >= before, code, "removing walls makes floors");
        sound(d, code + " walls");

        // A new room beyond the left side of the map.
        // Above every id ever given, even to the rooms just erased.
        const int greatest = greatestRoomId(original);
        stroke = {Tool::RoomFloor, {{-6, 4}, {-5, 4}, {-4, 4}, {-4, 5}}};
        r = applyStroke(d, stroke);
        check(r.grown && r.shift.x == 6 + EditGrowth && d.width() == original.width() + r.shift.x, code, "the map must grow");
        check(greatestRoomId(d) == greatest + 1 && d.roomAt(0 + EditGrowth, 4 + r.shift.y) == greatest + 1, code, "a new room with a fresh id");
        check(d.findRoom(greatest + 1)->role == Role::Hall && d.findRoom(greatest + 1)->cells.size() == 4, code, "wrong new room");
        sound(d, code + " grow");

        // Flooded, smoothed, and doors here and there.
        for (const Tool tool : {Tool::Flood, Tool::Natural, Tool::WoodDoor, Tool::IronDoor, Tool::RemoveDoor, Tool::Dry, Tool::Cut, Tool::AddWall, Tool::Opening}) {
            stroke = {tool, {}};
            for (int i = 0; i < d.width(); i += 3)
                stroke.cells.push_back({i, (i * 7) % d.height()});
            applyStroke(d, stroke);
            sound(d, code + ' ' + label(tool));
        }
        // What remains of the original rooms keeps its ids.
        for (const Room& room : original.rooms)
            if (const Room* now = d.findRoom(room.id))
                check(now->role == room.role, code, "ids are fixed");
    }
}

// From a blank map: two rooms which nothing joins, then a corridor, an opening
// and a door.
void byHand()
{
    Dungeon d = blankDungeon(DungeonSize::Small);
    fillArea(d, {5, 5, 6, 5}, Fill::NewRoom);
    fillArea(d, {14, 5, 6, 5}, Fill::NewRoom);
    check(d.rooms.size() == 2 && d.rooms[0].id == 0 && d.rooms[1].id == 1 && d.rooms[0].shape == Shape::Rectangle, "blank", "two rooms");
    check(pieces(d) == 2 && d.corridors.empty() && d.doors.empty(), "blank", "nothing is joined");
    check(findMapAnomalies(d).empty(), "blank", "isolated rooms are no anomaly");
    check(d.origin.code == "MANUEL" && d.edits == 2, "blank", "a blank map has no seed to mark");
    sound(d, "blank");

    // Three cells of wall between them: an opening goes through.
    check(openingAt(d, {11, 7}).size() == 3, "blank", "a way through the wall");
    applyStroke(d, {Tool::Opening, {{11, 7}}});
    check(pieces(d) == 1 && d.at(12, 7) == Cell::Corridor && d.roomAt(12, 7) == -1, "opening", "the opening is a passage");
    applyStroke(d, {Tool::WoodDoor, {{12, 7}}});
    check(d.doors.size() == 1 && !d.doors[0].alongX && d.doors[0].span == 1 && !has(d, Anomaly::Kind::OpenDoor), "door", "the door closes the passage");
    sound(d, "opening");

    // Within a room, the opening joins the room.
    fillArea(d, {7, 5, 1, 5}, Fill::Erase);
    check(has(d, Anomaly::Kind::SplitRoom), "split", "a room cut in two is reported");
    applyStroke(d, {Tool::Opening, {{7, 6}}});
    check(d.roomAt(7, 6) == 0 && !has(d, Anomaly::Kind::SplitRoom), "split", "an opening within a room is part of it");

    // A corridor drawn by hand, from one room to nowhere.
    Stroke corridor{Tool::CorridorFloor, {}};
    for (int y = 10; y < 16; ++y)
        corridor.cells.push_back({16, y});
    applyStroke(d, corridor);
    check(d.corridors.size() == 1 && d.corridors[0].from == 1 && d.corridors[0].to == -1 && d.corridors[0].path.size() == 6, "corridor", "a dead end");
    check(d.findRoom(1)->degree == 1, "corridor", "the room knows its corridor");
    applyStroke(d, {Tool::Flood, corridor.cells});
    check(d.water[{16, 12}] && parseMap(toJson(d)).map.water[{16, 12}] && parseMap(toJson(d)).map.at(16, 12) == Cell::Corridor, "corridor",
        "a flooded corridor is exported");
    sound(d, "corridor");

    // Painting next to a room makes it larger.
    applyStroke(d, {Tool::RoomFloor, {{20, 7}, {21, 7}}});
    check(d.roomAt(21, 7) == 1 && d.findRoom(1)->shape == Shape::Composite && d.rooms.size() == 2, "grow room", "the room grows");
    // Removing a whole room: its corridor leads nowhere, its id is not given again.
    fillArea(d, {14, 5, 8, 5}, Fill::Erase);
    check(!d.findRoom(1) && d.corridors.size() == 1 && d.corridors[0].from == -1, "remove room", "the corridor stays");
    fillArea(d, {30, 20, 3, 3}, Fill::Room);
    check(d.rooms.back().id == 2, "remove room", "ids are never given twice");
    setRole(d, 2, Role::Crypt);
    check(d.findRoom(2)->role == Role::Crypt, "role", "the role is set");
    sound(d, "remove room");

    // A portion set afterwards keeps clear of the ids.
    const Dungeon portion = generateRoom({Role::Treasure, Shape::Rectangle, 5, 5, 0, false, "T"});
    const Dungeon placed = placePortion(d, portion, {d.width() + 2, 0});
    check(placed.findRoom(0) && placed.findRoom(2) && placed.findRoom(3) && !placed.findRoom(1) && placed.rooms.size() == 3, "portion", "ids are kept");
    sound(placed, "portion");
}

void decor()
{
    Dungeon d = generate(Seed::parse("BM-DECOR", {}));
    const Room& room = d.rooms.front();
    const Rect box = room.bounds;
    const auto propsIn = [&](const Dungeon& m) {
        return std::count_if(m.props.begin(), m.props.end(), [&](const Prop& p) {
            return p.x >= static_cast<float>(box.x) && p.y >= static_cast<float>(box.y) && p.x < static_cast<float>(box.x + box.w) && p.y < static_cast<float>(box.y + box.h);
        });
    };
    fillArea(d, box, Fill::Erase);
    check(propsIn(d) == 0, "decor", "nothing stands in the rock");
    for (const Prop& p : d.props)
        if (p.kind == PropKind::Torch || p.kind == PropKind::Banner)
            check(!d.isFloor(static_cast<int>(p.x), static_cast<int>(p.y)), "decor", "nothing hangs over a floor");
    // Every torch hangs on a wall: opening it takes it down, with its flame.
    Dungeon e = generate(Seed::parse("BM-DECOR", {}));
    const auto torch = std::find_if(e.props.begin(), e.props.end(), [](const Prop& p) { return p.kind == PropKind::Torch; });
    if (torch != e.props.end()) {
        const Point wall{static_cast<int>(torch->x), static_cast<int>(torch->y)};
        const std::size_t props = e.props.size(), lights = e.lights.size();
        applyStroke(e, {Tool::RemoveWall, {wall}});
        check(e.props.size() == props - 1 && e.lights.size() == lights - 1, "torch", "the torch goes with its wall");
    }
}

void untouched()
{
    // A stroke which changes nothing is no change.
    Dungeon d = generate(Seed::parse("CM-SAME", {}));
    const std::string json = toJson(d);
    for (const Tool tool : {Tool::EraseFloor, Tool::Flood, Tool::RemoveDoor}) {
        const EditResult r = applyStroke(d, {tool, {{0, 0}, {1, 0}}});
        check(!r.done() && d.edits == 0 && toJson(d) == json, label(tool), "nothing to change");
    }
    check(!fillArea(d, {0, 0, 0, 5}, Fill::Erase).done(), "empty area", "nothing to change");
}

// The ends of a corridor, whichever way it goes.
std::multiset<int> endsOf(const Corridor& c)
{
    return {c.from, c.to};
}

bool corridorAnomaly(const Map& m)
{
    return has(m, Anomaly::Kind::BrokenCorridor) || has(m, Anomaly::Kind::CorridorInRock);
}

// Generated corridors, edited again and again: walled up, opened, cut in two,
// joined, shortened, then removed. A corridor cut short, walled up or left
// leading nowhere is a choice, never an anomaly.
void corridors()
{
    for (int a = 0; a < AlgorithmCount; ++a) {
        const std::string code = Seed{static_cast<Algorithm>(a), DungeonSize::Small, "COULOIR"}.code();
        const Dungeon original = generate(Seed::parse(code, {}));
        check(!corridorAnomaly(original), code, "a generated map is sound");

        // Where corridors cross: walled up, each one is cut; opened again, each
        // one is whole again, as before.
        const auto layout = [](const Map& m) {
            std::set<std::tuple<int, int, int, int>> out;
            for (const Corridor& c : m.corridors)
                out.insert({c.id, std::min(c.from, c.to), std::max(c.from, c.to), c.width});
            return out;
        };
        for (const Corridor& c : original.corridors)
            for (const Point p : c.path) {
                if (original.at(p.x, p.y) != Cell::Corridor)
                    continue;
                const auto crossing = std::count_if(original.corridors.begin(), original.corridors.end(), [&](const Corridor& k) {
                    return std::find(k.path.begin(), k.path.end(), p) != k.path.end();
                });
                if (crossing < 2)
                    continue;
                Dungeon x = original;
                applyStroke(x, {Tool::AddWall, {p}});
                check(layout(x) != layout(original) && !corridorAnomaly(x), code, "a crossing walled up cuts its corridors");
                sound(x, code + " crossing walled");
                applyStroke(x, {Tool::RemoveWall, {p}});
                check(layout(x) == layout(original), code, "a crossing opened again joins its corridors as they were");
                sound(x, code + " crossing opened");
                goto crossed;
            }
    crossed:

        // A door on the path of a corridor, which only this one goes through.
        const Door* door = nullptr;
        const Corridor* corridor = nullptr;
        for (const Door& dr : original.doors) {
            const std::vector<Point> cells = cellsOf(dr);
            std::vector<const Corridor*> through;
            for (const Corridor& c : original.corridors)
                if (std::any_of(c.path.begin(), c.path.end(), [&](Point p) { return std::find(cells.begin(), cells.end(), p) != cells.end(); }))
                    through.push_back(&c);
            if (through.size() == 1 && through[0]->from >= 0 && through[0]->to >= 0 && through[0]->from != through[0]->to) {
                door = &dr, corridor = through[0];
                break;
            }
        }
        if (!door)
            continue;
        const int id = corridor->id;
        const std::multiset<int> ends = endsOf(*corridor);
        const std::size_t count = original.corridors.size();
        const std::vector<Point> doorway = cellsOf(*door);
        Dungeon d = original;
        const auto same = [&](const std::string& step) {
            const Corridor* c = d.findCorridor(id);
            check(c && endsOf(*c) == ends && d.corridors.size() == count, code + ' ' + step, "the corridor must be as it was");
        };

        // The door taken away, the passage walled up: a dead end.
        applyStroke(d, {Tool::RemoveDoor, {doorway.front()}});
        check(d.doors.size() == original.doors.size() - 1 && !corridorAnomaly(d), code, "no door");
        for (int round = 0; round < 3; ++round) {
            const std::string step = "round " + std::to_string(round);
            applyStroke(d, {Tool::AddWall, doorway});
            const Corridor* c = d.findCorridor(id);
            check(c && (c->from < 0) != (c->to < 0) && !corridorAnomaly(d), code + ' ' + step, "walled up, it leads nowhere on one side");
            sound(d, code + " walled " + step);
            // Opened again: the same corridor, to the same rooms.
            applyStroke(d, {Tool::RemoveWall, doorway});
            check(!corridorAnomaly(d), code + ' ' + step, "opened again");
            same("opened " + step);
            sound(d, code + " opened " + step);
        }
        // Cut in the middle, far from the rooms: two corridors, then one again.
        const Corridor c = *d.findCorridor(id); // a copy: the edits move the corridors
        // Away from the rooms, and from the other corridors.
        const auto alone = [&](Point p) {
            return std::none_of(d.corridors.begin(), d.corridors.end(), [&](const Corridor& k) {
                return k.id != id && std::any_of(k.path.begin(), k.path.end(), [&](Point q) { return std::abs(q.x - p.x) + std::abs(q.y - p.y) <= 1; });
            });
        };
        std::vector<Point> inner;
        for (const Point p : c.path)
            if (d.at(p.x, p.y) == Cell::Corridor && alone(p) && std::all_of(std::begin(Directions), std::end(Directions), [&](Point q) { return d.roomAt(p.x + q.x, p.y + q.y) < 0; }))
                inner.push_back(p);
        if (inner.size() >= 3 && c.width == 1) {
            const Point middle = inner[inner.size() / 2];
            applyStroke(d, {Tool::AddWall, {middle}});
            const Corridor* kept = d.findCorridor(id);
            check(kept && d.corridors.size() == count + 1 && !corridorAnomaly(d), code, "cut in two");
            const Corridor piece = d.corridors.back();
            check(piece.id >= original.nextCorridorId && piece.id != id && (piece.from < 0 || piece.to < 0), code, "the other piece is a new corridor");
            sound(d, code + " cut");
            applyStroke(d, {Tool::RemoveWall, {middle}});
            same("joined");
            check(!d.findCorridor(piece.id), code, "the piece goes back into the corridor");
            sound(d, code + " joined");
            // Its id is never given again.
            applyStroke(d, {Tool::AddWall, {middle}});
            check(d.corridors.back().id > piece.id, code, "a new id each time");
            applyStroke(d, {Tool::RemoveWall, {middle}});
            same("joined again");
        }

        // Shortened: half of its floor goes, the rest is still a corridor.
        std::vector<Point> floor;
        for (const Point p : d.findCorridor(id)->path)
            if (d.at(p.x, p.y) == Cell::Corridor)
                floor.push_back(p);
        const std::vector<Point> half(floor.begin() + static_cast<std::ptrdiff_t>(floor.size() / 2), floor.end());
        if (floor.size() >= 4) {
            applyStroke(d, {Tool::EraseFloor, half});
            check(!corridorAnomaly(d), code, "shortened");
            sound(d, code + " shortened");
        }

        // Removed altogether: every corridor floor of it, wide or not.
        Stroke erase{Tool::EraseFloor, {}};
        const int reach = c.width / 2 + 1;
        for (const Point p : original.findCorridor(id)->path)
            for (int y = p.y - reach; y <= p.y + reach; ++y)
                for (int x = p.x - reach; x <= p.x + reach; ++x)
                    if (d.inside(x, y) && d.at(x, y) == Cell::Corridor)
                        erase.cells.push_back({x, y});
        applyStroke(d, erase);
        check(!d.findCorridor(id) && !corridorAnomaly(d), code, "a corridor removed altogether leaves nothing behind");
        for (const Room& r : d.rooms)
            if (r.id == *ends.begin() || r.id == *ends.rbegin())
                check(r.degree == original.findRoom(r.id)->degree - 1 || r.degree < original.findRoom(r.id)->degree, code, "its rooms lose it");
        sound(d, code + " removed");
    }

    // By hand: a dead end drawn, shortened, walled and opened, which never joins
    // the corridor drawn next to it.
    Dungeon d = blankDungeon(DungeonSize::Small);
    fillArea(d, {5, 5, 6, 5}, Fill::NewRoom);
    Stroke way{Tool::CorridorFloor, {}};
    for (int x = 11; x < 20; ++x)
        way.cells.push_back({x, 7});
    applyStroke(d, way);
    const int id = d.corridors.front().id;
    check(d.corridors.size() == 1 && endsOf(d.corridors[0]) == std::multiset<int>{-1, 0}, "dead end", "drawn from the room");
    applyStroke(d, {Tool::EraseFloor, {{18, 7}, {19, 7}}});
    check(d.findCorridor(id)->path.size() == 7 && !corridorAnomaly(d), "dead end", "shortened");
    applyStroke(d, {Tool::AddWall, {{11, 7}}});
    check(endsOf(*d.findCorridor(id)) == std::multiset<int>{-1, -1} && !corridorAnomaly(d), "dead end", "walled up: isolated");
    applyStroke(d, {Tool::RemoveWall, {{11, 7}}});
    check(endsOf(*d.findCorridor(id)) == std::multiset<int>{-1, 0} && d.findCorridor(id)->path.size() == 7, "dead end", "opened again");
    applyStroke(d, {Tool::CorridorFloor, {{18, 7}, {19, 7}, {20, 7}}});
    check(d.corridors.size() == 2 && !corridorAnomaly(d), "dead end", "a stroke is a corridor of its own");
    sound(d, "dead end");
}

} // namespace

int main()
{
    generated();
    byHand();
    corridors();
    decor();
    untouched();
    std::cout << (failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
