#pragma once

#include "core/Rng.hpp"
#include "gen/Dungeon.hpp"

#include <cstdint>
#include <vector>

namespace dg {

struct Mask {
    int w = 0, h = 0;
    std::vector<std::uint8_t> cells;

    Mask(int width, int height, std::uint8_t value = 0)
        : w(width), h(height), cells(static_cast<std::size_t>(width * height), value) {}
    bool at(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h && cells[static_cast<std::size_t>(y * w + x)]; }
    void set(int x, int y, bool v)
    {
        if (x >= 0 && y >= 0 && x < w && y < h)
            cells[static_cast<std::size_t>(y * w + x)] = v;
    }
    void fill(int x0, int y0, int width, int height, bool v)
    {
        for (int y = y0; y < y0 + height; ++y)
            for (int x = x0; x < x0 + width; ++x)
                set(x, y, v);
    }
};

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
