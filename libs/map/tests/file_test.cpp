// Map: writing it and reading it back.
#include "check.hpp"
#include "sample.hpp"

#include <fstream>

using namespace dg;

namespace {

Json sampleJson()
{
    return Json::parse(toJson(sampleMap()));
}

// The sample, with one change that should make it unreadable.
template <typename F>
bool rejects(F&& change)
{
    Json json = sampleJson();
    change(json);
    return fails([&] { parseMap(json.dump()); });
}

void roundTrip()
{
    const Map a = sampleMap(), b = parseMap(toJson(a)).map;
    CHECK(a.author == b.author && a.origin == b.origin && a.name == b.name);
    CHECK(a.cells == b.cells && a.roomIds == b.roomIds && a.smoothness == b.smoothness && a.water == b.water);
    CHECK(b.rooms.size() == 2 && b.corridors.size() == 1 && b.doors.size() == 1);
    for (std::size_t i = 0; i < a.rooms.size(); ++i) {
        const Room &p = a.rooms[i], &q = b.rooms[i];
        CHECK(p.id == q.id && p.bounds == q.bounds && p.shape == q.shape && p.role == q.role && p.cells == q.cells);
        CHECK(p.center == q.center && p.degree == q.degree && p.key == q.key && p.name == q.name);
    }
    const Corridor &c = a.corridors[0], &d = b.corridors[0];
    CHECK(c.id == d.id && c.from == d.from && c.to == d.to && c.width == d.width && c.path == d.path);
    const Door &e = a.doors[0], &f = b.doors[0];
    CHECK(e.id == f.id && e.pos == f.pos && e.span == f.span && e.alongX == f.alongX && e.iron == f.iron);
    CHECK(toJson(a) == toJson(b));
    CHECK(b.findRoom(7) && b.findRoom(7)->name == "Le trône" && !b.findRoom(0) && b.findDoor(4) && b.findCorridor(2));
}

// A dead end leads to one room, or to none.
void deadEnds()
{
    Map m = sampleMap();
    m.corridors[0].to = -1;
    m.corridors.push_back({-1, -1, 2, {{6, 4}, {7, 4}}, 5});
    m.rooms[1].degree = 0;
    const std::string json = toJson(m);
    const Map b = parseMap(json).map;
    CHECK(Json::parse(json)["base"]["corridors"][0]["to"].is_null());
    CHECK(b.corridors[0].from == 3 && b.corridors[0].to == -1 && b.corridors[1].from == -1 && b.corridors[1].to == -1);
    CHECK(b.rooms[0].degree == 1 && b.rooms[1].degree == 0 && toJson(b) == json);
    CHECK(rejects([](Json& j) { j["base"]["corridors"][0]["from"] = -1; }));
    CHECK(rejects([](Json& j) { j["base"]["corridors"][0].erase("to"); }));
}

void content()
{
    const Json json = sampleJson();
    CHECK(json["format"] == "dungeon-map" && json["version"] == 1 && json["layers"].empty());
    const Json& base = json["base"];
    CHECK(base["entrance"]["room"] == 3 && base["boss"]["room"] == 7);
    CHECK(base["grid"]["tiles"][3] == "#....####.~..#");
    CHECK(!base["rooms"][0].contains("key") && base["rooms"][1]["key"] == "throne");
}

// What other versions may write.
void tolerance()
{
    Json json = sampleJson();
    json["base"]["grid"].erase("smoothness");
    json["base"]["rooms"][0]["role"] = "kitchen";
    json["base"]["grid"]["legend"]["!"] = {{"type", "lava"}, {"walkable", false}};
    json["base"]["novelty"] = 1;
    const Map m = parseMap(json.dump()).map;
    CHECK(m.smoothness == Grid<std::uint8_t>(14, 8));
    CHECK(m.rooms[0].role == Role::Hall);
}

void errors()
{
    CHECK(!rejects([](Json&) {}));
    CHECK(fails([] { parseMap(""); }) && fails([] { parseMap("[]"); }) && fails([] { parseMap("{\"format\": \"other\"}"); }));
    CHECK(fails([] { parseMap(toJson(sampleMap()).substr(0, 500)); }));
    CHECK(rejects([](Json& j) { j["version"] = 2; }));
    CHECK(rejects([](Json& j) { j.erase("layers"); }));
    CHECK(rejects([](Json& j) { j["base"].erase("doors"); }));
    CHECK(rejects([](Json& j) { j["base"]["name"] = 4; }));
    CHECK(rejects([](Json& j) { j["base"]["grid"]["width"] = 13; }));
    CHECK(rejects([](Json& j) { j["base"]["grid"]["width"] = -1; }));
    CHECK(rejects([](Json& j) { j["base"]["grid"]["height"] = 1000000000; }));
    CHECK(rejects([](Json& j) { j["base"]["grid"]["tiles"][2] = "?"; }));
    CHECK(rejects([](Json& j) { j["base"]["grid"]["legend"].erase("#"); }));
    CHECK(rejects([](Json& j) { j["base"]["grid"]["rooms"][0][0] = 12; }));
    CHECK(rejects([](Json& j) { j["base"]["rooms"][1]["id"] = 3; }));
    CHECK(rejects([](Json& j) { j["base"]["corridors"][0]["path"][0] = {99, 0}; }));
    CHECK(rejects([](Json& j) { j["base"]["doors"][0]["cells"] = Json::array(); }));
    CHECK(fails([] { readMap("/nowhere/at/all.json"); }));
}

void files()
{
    const TempDir dir;
    const auto first = exportInto(sampleMap(), dir.path / "new"), second = exportInto(sampleMap(), dir.path / "new");
    CHECK(first.filename() == "BM-ABC.json" && second.filename() == "BM-ABC_2.json");
    CHECK(readMap(first).map.cells == sampleMap().cells);
    CHECK(fails([&] { exportTo(sampleMap(), first); })); // never overwrites
}

} // namespace

int main()
{
    roundTrip();
    deadEnds();
    content();
    tolerance();
    errors();
    files();
    return failures ? 1 : 0;
}
