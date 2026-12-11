#include "dg/ui/Trace.hpp"

#include <cstdlib>

namespace dg {

std::vector<Point> cellsBetween(Point a, Point b)
{
    // Along the straight line, one step at a time on either axis.
    std::vector<Point> out{a};
    const int dx = std::abs(b.x - a.x), dy = std::abs(b.y - a.y);
    const int sx = b.x > a.x ? 1 : -1, sy = b.y > a.y ? 1 : -1;
    Point p = a;
    int done = 0, error = 0; // error: twice the distance to the line, scaled by dx and dy
    for (int steps = dx + dy; done < steps; ++done) {
        // Moving along x leaves the line by `error + dy`, along y by `error - dx`.
        if (std::abs(error + 2 * dy) <= std::abs(error - 2 * dx)) {
            p.x += sx;
            error += 2 * dy;
        } else {
            p.y += sy;
            error -= 2 * dx;
        }
        out.push_back(p);
    }
    return out;
}

void Trace::begin(Point cell)
{
    clear();
    m_active = true;
    m_last = cell;
    add(cell);
}

void Trace::extend(Point cell)
{
    if (!m_active || cell == m_last)
        return;
    for (const Point p : cellsBetween(m_last, cell))
        add(p);
    m_last = cell;
}

void Trace::clear()
{
    m_active = false;
    m_cells.clear();
    m_seen.clear();
}

void Trace::add(Point cell)
{
    if (m_seen.insert({cell.x, cell.y}).second)
        m_cells.push_back(cell);
}

} // namespace dg
