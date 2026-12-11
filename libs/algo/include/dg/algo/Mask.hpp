#pragma once

#include "dg/core/Grid.hpp"

#include <cstdint>
#include <vector>

namespace dg {

using Mask = Grid<std::uint8_t>; // 0 or 1

// 4-connected components, in scan order.
std::vector<std::vector<Point>> components(const Mask& mask);

// How many of the four cells around are set.
int neighbours(const Mask& mask, Point p);

// One pass of the cave cellular automaton: every cell follows the majority of
// the 3x3 block around it. Outside counts as 0.
void smooth(Mask& mask);

// Sets the cells which have at least `least` of their four neighbours set.
void fillGaps(Mask& mask, int least);

} // namespace dg
