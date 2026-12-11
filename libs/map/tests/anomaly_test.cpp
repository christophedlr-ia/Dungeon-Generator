#include "dg/map/Anomaly.hpp"

#include "check.hpp"
#include "sample.hpp"

#include <algorithm>
#include <cmath>

using namespace dg;
using Kind = Anomaly::Kind;

int main()
{
    MapFile file;
    file.map = sampleMap();
    Layer& lights = file.layers["lighting"];
    Layer& furniture = file.layers["furniture"];

    Entity torch;
    torch.type = "torch", torch.x = 2.5, torch.y = 1.5, torch.cell = Point{2, 1}, torch.room = 3;
    const int torchId = furniture.add(torch);
    Entity light = torch;
    light.source = Source{"furniture", torchId};
    const int lightId = lights.add(light);

    const auto has = [&](Kind kind, int id) {
        const auto all = findAnomalies(file, "lighting");
        return all.size() == 1 && all[0].kind == kind && all[0].id == id && all[0].target == Anomaly::Target::Entity && !all[0].reason.empty();
    };
    const auto clean = [&] { return findAnomalies(file, "lighting").empty(); };
    CHECK(clean() && findAnomalies(file, "unknown").empty());

    // The torch vanishes: only the light is at fault, until it lets go.
    furniture.remove(torchId);
    CHECK(has(Kind::MissingSource, lightId) && findAnomalies(file, "furniture").empty());
    CHECK(findAnomalies(file, "lighting")[0].reason == "L'objet n° 0 n'existe plus dans la couche « furniture ».");
    // A new torch does not take its place.
    furniture.add(torch);
    CHECK(has(Kind::MissingSource, lightId));
    file.layers.erase("furniture");
    CHECK(has(Kind::MissingSource, lightId));
    file.unreadable["furniture"] = "broken";
    CHECK(has(Kind::MissingSource, lightId));
    lights.find(lightId)->source.reset();
    CHECK(clean());

    const auto with = [&](auto&& change, Kind kind) {
        const Entity saved = *lights.find(lightId);
        change(*lights.find(lightId));
        const bool found = has(kind, lightId);
        *lights.find(lightId) = saved;
        return found && clean();
    };
    CHECK(with([](Entity& e) { e.room = 0; }, Kind::MissingRoom));
    CHECK(with([](Entity& e) { e.cell = Point{0, 0}; }, Kind::NotFloor));
    CHECK(with([](Entity& e) { e.cell = Point{500, 500}; }, Kind::NotFloor));
    CHECK(with([](Entity& e) { e.x = 14.5; }, Kind::OutsideMap));
    CHECK(with([](Entity& e) { e.y = std::nan(""); }, Kind::OutsideMap));

    // Both twins are at fault; empty keys are not keys.
    const int twin = lights.add(light);
    lights.find(twin)->source.reset();
    CHECK(clean());
    lights.find(lightId)->key = lights.find(twin)->key = "same";
    const auto keys = findAnomalies(file, "lighting");
    CHECK(keys.size() == 2 && std::all_of(keys.begin(), keys.end(), [](const Anomaly& a) { return a.kind == Kind::DuplicateKey; }));
    lights.find(twin)->key.clear();
    lights.find(twin)->id = lightId;
    CHECK(findAnomalies(file, "lighting").size() == 2 && findAnomalies(file, "lighting")[0].kind == Kind::DuplicateId);
    lights.entities.pop_back();

    lights.annotations = {{"rooms", {{"3", Json::object()}, {"4", Json::object()}}}, {"doors", {{"4", Json::object()}}}, {"corridors", {{"2", Json::object()}}}};
    const auto notes = findAnomalies(file, "lighting");
    CHECK(notes.size() == 1 && notes[0].kind == Kind::MissingElement && notes[0].target == Anomaly::Target::Room && notes[0].id == 4);
    return failures ? 1 : 0;
}
