#pragma once

#include "dg/core/Grid.hpp"
#include "dg/core/Rng.hpp"

#include <cstdint>
#include <vector>

// Integers only: floats could differ from one machine to another.
namespace dg {

// Perlin gradient noise, about +-5000, with `period` cells between the lattice
// points. Expects positive coordinates.
int perlin(int x, int y, int period, std::uint32_t seed);

// Simplex noise: a lattice of triangles rather than squares, hence no favoured
// direction. `scale` is the size of its details, in cells. Expects positive
// coordinates.
int simplex(int x, int y, int scale, std::uint32_t seed);

struct Terrain {
    int lattice = 16;     // cells between the first heights, a power of two
    int height = 1000;    // these are drawn within +-height
    int roughness = 900;  // largest amount added at the first step...
    int decay = 55;       // ...and what is left of it at the next one, in %
};
// Diamond-square: a fractal terrain, which covers at least width x height.
Grid<int> diamondSquare(int width, int height, const Terrain& terrain, Rng& rng);

// The value below which lie `percent` % of the others, from 0 to 99.
// The values must not be empty.
int percentile(std::vector<int> values, int percent);

} // namespace dg
