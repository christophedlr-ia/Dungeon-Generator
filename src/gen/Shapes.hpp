#pragma once

#include "dg/core/Grid.hpp"
#include "dg/core/Rng.hpp"
#include "gen/Dungeon.hpp"

#include <cstdint>
#include <vector>

namespace dg {

using Mask = Grid<std::uint8_t>; // 0 or 1

// 4-connected components, in scan order.
std::vector<std::vector<Point>> components(const Mask& mask);

// One smoothing pass of the cave cellular automaton; outside counts as rock.
void smoothCave(Mask& mask);

// Picks a shape suited to the given box.
Shape randomShape(int w, int h, Rng& rng);

// Builds a connected room; may change the shape to Rectangle when the box is
// too small for the requested one.
Mask buildShape(Shape& shape, int w, int h, Rng& rng);

} // namespace dg
