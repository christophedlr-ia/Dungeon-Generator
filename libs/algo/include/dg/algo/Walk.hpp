#pragma once

#include "dg/core/Geometry.hpp"
#include "dg/core/Rng.hpp"

namespace dg {

// Drunkard's walk: every step goes any way, and is lost when `open(Point)`
// refuses the cell. `visit(Point)` is called after each of the others.
template <typename Open, typename Visit>
void randomWalk(Point start, int steps, Rng& rng, Open&& open, Visit&& visit)
{
    Point p = start;
    for (int step = 0; step < steps; ++step) {
        const Point dir = Directions[rng.range(0, 3)];
        const Point n{p.x + dir.x, p.y + dir.y};
        if (!open(n))
            continue;
        p = n;
        visit(p);
    }
}

} // namespace dg
