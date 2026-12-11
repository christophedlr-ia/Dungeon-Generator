#pragma once

#include "dg/core/Geometry.hpp"
#include "dg/core/Rng.hpp"

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

namespace dg {

// What lies on each side, in the order of Directions: two neighbours must have
// the same number on the side they share. Any numbers from 0 to 255 will do.
struct WaveTile {
    std::array<int, 4> sides{};
    int weight = 1; // how likely it is, at least 1
};

// Wave Function Collapse: fills a grid with tiles whose sides all match. With a
// `border`, this is the only side allowed around the grid.
// Gives the index of each tile, row by row; empty if it found no solution.
// At most 256 tiles, else throws std::invalid_argument.
std::vector<std::size_t> collapseWave(int columns, int rows, const std::vector<WaveTile>& tiles, std::optional<int> border, Rng& rng);

} // namespace dg
