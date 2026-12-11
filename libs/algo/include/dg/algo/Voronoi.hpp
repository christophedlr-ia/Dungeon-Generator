#pragma once

#include "dg/core/Grid.hpp"

#include <vector>

namespace dg {

// Index of the closest site to each cell of the area, -1 elsewhere.
Grid<int> voronoi(int width, int height, const Rect& area, const std::vector<Point>& sites);

// Lloyd relaxation: moves each site to the middle of its region, which evens
// the regions out.
std::vector<Point> relaxed(const std::vector<Point>& sites, const Grid<int>& owners);

} // namespace dg
