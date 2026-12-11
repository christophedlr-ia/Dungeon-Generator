#pragma once

#include "dg/map/Layer.hpp"
#include "dg/map/Map.hpp"

#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>

namespace dg {

// The "dungeon-map" exchange format. The map editor creates the files; each
// other editor then reads everything, but only writes its own layer.
constexpr int MapFormatVersion = 1;

// Every failure to read or write a map.
struct MapError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct MapFile {
    Map map;
    std::map<std::string, Layer, std::less<>> layers;
    // Layers which make no sense, and why. They do not stop an editor whose own
    // layer is fine, and stay untouched in the file.
    std::map<std::string, std::string, std::less<>> unreadable;
};

// --- Map editor ---------------------------------------------------------------

// Whole file, without any layer.
std::string toJson(const Map& map);

// Both never overwrite a file, which may have got layers since.
void exportTo(const Map& map, const std::filesystem::path& file);
// Picks a free name after the code of the map, and returns the path of the file.
std::filesystem::path exportInto(const Map& map, const std::filesystem::path& directory);

// --- Other editors ------------------------------------------------------------

MapFile parseMap(std::string_view text);
MapFile readMap(const std::filesystem::path& file);

// Reads the file again and replaces this one layer: whatever the other editors
// have saved in the meantime is kept. The file is never left half written.
void saveLayer(const std::filesystem::path& file, std::string_view name, const Layer& layer);
void removeLayer(const std::filesystem::path& file, std::string_view name);

} // namespace dg
