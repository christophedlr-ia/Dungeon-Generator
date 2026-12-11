#pragma once

#include "dg/core/Geometry.hpp"

#include <set>
#include <utility>
#include <vector>

namespace dg {

// Cells from `a` to `b`, both included, each beside the previous one: never on
// a corner, so that what is drawn this way can be walked along.
std::vector<Point> cellsBetween(Point a, Point b);

// Cells which the mouse goes over while a button is held, to draw several of
// them at once: in order, each once, and without any gap even when the mouse
// moves fast.
class Trace {
public:
    void begin(Point cell);
    // Adds the cells on the way from the last one.
    void extend(Point cell);
    void clear();

    bool active() const { return m_active; }
    const std::vector<Point>& cells() const { return m_cells; }

private:
    bool m_active = false;
    Point m_last;
    std::vector<Point> m_cells;
    std::set<std::pair<int, int>> m_seen;

    void add(Point cell);
};

} // namespace dg
