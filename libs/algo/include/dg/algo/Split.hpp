#pragma once

#include "dg/core/Geometry.hpp"
#include "dg/core/Rng.hpp"

#include <utility>

namespace dg {

// Binary space partitioning, one cut at a time.

// Whether both halves could be at least `least` wide and high.
constexpr bool canSplit(const Rect& area, int least)
{
    return area.w >= 2 * least || area.h >= 2 * least;
}

// Across the longest side, somewhere around the middle. The area must be large
// enough: see canSplit.
std::pair<Rect, Rect> split(const Rect& area, int least, Rng& rng);

} // namespace dg
