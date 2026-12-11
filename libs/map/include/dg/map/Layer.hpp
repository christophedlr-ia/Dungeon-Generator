#pragma once

#include "dg/map/Map.hpp"

#include <nlohmann/json.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dg {

// Keeps the order of the members, so that saving a file does not shuffle it.
using Json = nlohmann::ordered_json;

// Entity of another layer, such as the torch a light comes from. It may well
// have vanished since: see Anomaly.hpp.
struct Source {
    std::string layer;
    int id = 0;
    bool operator==(const Source&) const = default;
};

// Anything a layer sets on the map. The empty members are left out of the file.
struct Entity {
    int id = 0; // fixed, given by Layer::add
    std::string key, name; // up to the user
    std::string type;
    double x = 0, y = 0; // centre, in cells
    std::optional<Point> cell; // floor cell it stands on, or faces when it hangs on a wall
    std::optional<int> room;
    std::optional<bool> solid;
    std::optional<double> size;
    std::optional<double> rotation; // degrees, clockwise
    std::optional<Source> source;
    Json properties = Json::object(); // whatever is specific to this type
    Json extra = Json::object();      // members unknown to this version, kept as they are

    bool operator==(const Entity&) const = default;
};

// What one editor adds to the map.
struct Layer {
    Author author;
    std::string seed; // of the editor, if it generates anything
    std::vector<Entity> entities;
    // Properties added to the elements of the map:
    // {"rooms": {"<id>": {...}}, "corridors": ..., "doors": ...}
    Json annotations = Json::object();
    Json data;  // anything else
    Json extra = Json::object();
    int nextId = 0;

    // Gives the entity an id which no other has ever had in this layer, and
    // returns it.
    int add(Entity entity);
    bool remove(int id);
    // The pointer is lost as soon as an entity is added or removed.
    Entity* find(int id);
    const Entity* find(int id) const;

    bool operator==(const Layer&) const = default;
};

// "lighting", "my-game.quests"...
bool isLayerName(std::string_view name);

Json toJson(const Layer& layer);
// Throws MapError.
Layer layerFromJson(const Json& json);

} // namespace dg
