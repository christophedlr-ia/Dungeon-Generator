#pragma once

#include "dg/algo/Mask.hpp"
#include "dg/core/Rng.hpp"
#include "gen/Dungeon.hpp"

namespace dg {

// Picks a shape suited to the given box.
Shape randomShape(int w, int h, Rng& rng);

// Builds a connected room; may change the shape to Rectangle when the box is
// too small for the requested one.
Mask buildShape(Shape& shape, int w, int h, Rng& rng);

} // namespace dg
