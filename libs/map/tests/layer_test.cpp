// Layers: entities, and saving one without touching the rest.
#include "check.hpp"
#include "sample.hpp"

#include <fstream>
#include <iterator>

using namespace dg;

namespace {

Layer sampleLayer()
{
    Layer l;
    l.author = {"Furniture-Editor", "0.1.0"};
    Entity torch;
    torch.type = "torch", torch.x = 2.5, torch.y = 1, torch.cell = Point{2, 1}, torch.room = 3;
    torch.key = "torch-1", torch.name = "Torche de l'entrée";
    l.add(torch);
    Entity chest;
    chest.type = "chest", chest.x = 11.5, chest.y = 3.5, chest.solid = true, chest.size = 1.5, chest.rotation = 90;
    chest.source = Source{"other", 4};
    chest.properties["locked"] = true;
    l.add(chest);
    l.annotations["rooms"]["3"]["smell"] = "mould";
    l.data = {1, 2};
    return l;
}

std::string text(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void entities()
{
    Layer l = sampleLayer();
    CHECK(l.entities[0].id == 0 && l.entities[1].id == 1);
    CHECK(l.find(1) && l.find(1)->type == "chest" && !l.find(2));
    // An id is never given twice, even after saving.
    CHECK(l.remove(1) && !l.remove(1));
    l = layerFromJson(toJson(l));
    CHECK(l.add({}) == 2);
}

void roundTrip()
{
    const Layer a = sampleLayer();
    CHECK(layerFromJson(toJson(a)) == a);
    CHECK(layerFromJson(Json::parse(toJson(a).dump())) == a);

    // Whatever this version does not know survives.
    Json json = toJson(a);
    json["novelty"] = "x";
    json["entities"][0]["colour"] = {1, 2, 3};
    CHECK(toJson(layerFromJson(json)) == json);
}

void errors()
{
    const auto rejects = [](auto&& change) {
        Json json = toJson(sampleLayer());
        change(json);
        return fails([&] { layerFromJson(json); });
    };
    CHECK(!rejects([](Json&) {}));
    CHECK(rejects([](Json& j) { j.erase("generator"); }));
    CHECK(rejects([](Json& j) { j["entities"] = 3; }));
    CHECK(rejects([](Json& j) { j["entities"][0].erase("x"); }));
    CHECK(rejects([](Json& j) { j["entities"][0]["id"] = "torch"; }));
    CHECK(rejects([](Json& j) { j["entities"][0]["id"] = -1; }));
    CHECK(rejects([](Json& j) { j["entities"][0]["cell"] = {1}; }));
    CHECK(rejects([](Json& j) { j["entities"][1]["source"] = "other"; }));
    CHECK(rejects([](Json& j) { j["annotations"]["rooms"]["cellar"] = Json::object(); }));
    CHECK(rejects([](Json& j) { j = 1; }));

    CHECK(isLayerName("lighting") && isLayerName("my-game.quests2"));
    CHECK(!isLayerName("") && !isLayerName("-a") && !isLayerName("a-") && !isLayerName("a..b") && !isLayerName("Light"));
}

void files()
{
    const TempDir dir;
    const auto file = dir.path / "map.json";
    exportTo(sampleMap(), file);
    const std::string original = text(file);

    saveLayer(file, "furniture", sampleLayer());
    MapFile read = readMap(file);
    CHECK(read.layers.size() == 1 && read.layers.at("furniture") == sampleLayer());

    // Another editor: both layers stay, as well as one which makes no sense.
    Json json = Json::parse(text(file));
    json["layers"]["broken"] = {{"entities", 5}};
    json["novelty"] = 1;
    std::ofstream(file) << json.dump();
    Layer lights;
    lights.author = {"Lighting-Editor", "0.1.0"};
    saveLayer(file, "lighting", lights);
    read = readMap(file);
    CHECK(read.layers.size() == 2 && read.layers.contains("lighting") && read.layers.at("furniture") == sampleLayer());
    CHECK(read.unreadable.size() == 1 && read.unreadable.contains("broken"));
    json = Json::parse(text(file));
    CHECK(json["novelty"] == 1 && json["layers"]["broken"]["entities"] == 5);

    // Without its layers, the file is back to the very same text.
    for (const char* name : {"furniture", "lighting", "broken"})
        removeLayer(file, name);
    json = Json::parse(text(file));
    json.erase("novelty");
    std::ofstream(file) << json.dump();
    removeLayer(file, "nothing");
    CHECK(text(file) == original);

    // Nothing is written on failure.
    CHECK(fails([&] { saveLayer(file, "Wrong Name", lights); }));
    CHECK(text(file) == original);
    std::ofstream(file) << "not a map";
    CHECK(fails([&] { saveLayer(file, "lighting", lights); }));
    CHECK(text(file) == "not a map");
    CHECK(fails([&] { saveLayer(dir.path / "none.json", "lighting", lights); }));
    CHECK(std::distance(std::filesystem::directory_iterator(dir.path), {}) == 1); // no draft left
}

void links()
{
    const TempDir dir;
    const auto file = dir.path / "map.json", link = dir.path / "link.json";
    exportTo(sampleMap(), file);
    std::filesystem::create_symlink(file, link);
    saveLayer(link, "furniture", sampleLayer());
    CHECK(std::filesystem::is_symlink(link) && readMap(file).layers.contains("furniture"));
}

} // namespace

int main()
{
    entities();
    roundTrip();
    errors();
    files();
    links();
    return failures ? 1 : 0;
}
