#pragma once

#include "gen/Dungeon.hpp"

#include <filesystem>
#include <string>

namespace dg {

// The "dungeon-map" exchange format, described by schema/dungeon-map.schema.json.
// This generator writes "base"; the others only ever add their own entry to
// "layers", so that they can run in any order.
constexpr int MapFormatVersion = 1;

std::string toJson(const Dungeon& dungeon);

// Both throw std::runtime_error on failure and never overwrite a file, which
// may have been enriched by other generators since.
void exportTo(const Dungeon& dungeon, const std::filesystem::path& file);
// Picks a free name after the seed, and returns the path of the file.
std::filesystem::path exportInto(const Dungeon& dungeon, const std::filesystem::path& directory);

} // namespace dg
