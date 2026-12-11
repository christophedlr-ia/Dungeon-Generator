#include "dg/algo/Mask.hpp"

#include <utility>

namespace dg {

std::vector<std::vector<Point>> components(const Mask& mask)
{
    std::vector<std::vector<Point>> out;
    Mask seen(mask.width(), mask.height());
    for (int y = 0; y < mask.height(); ++y) {
        for (int x = 0; x < mask.width(); ++x) {
            if (!mask.at(x, y) || seen.at(x, y))
                continue;
            std::vector<Point> cells{{x, y}};
            seen.set(x, y, true);
            for (std::size_t i = 0; i < cells.size(); ++i) {
                const Point p = cells[i];
                for (const Point d : Directions) {
                    const Point n{p.x + d.x, p.y + d.y};
                    if (mask.at(n.x, n.y) && !seen.at(n.x, n.y)) {
                        seen.set(n.x, n.y, true);
                        cells.push_back(n);
                    }
                }
            }
            out.push_back(std::move(cells));
        }
    }
    return out;
}

int neighbours(const Mask& mask, Point p)
{
    int count = 0;
    for (const Point dir : Directions)
        count += mask.at(p.x + dir.x, p.y + dir.y);
    return count;
}

void smooth(Mask& mask)
{
    const Mask old = mask;
    for (int y = 0; y < mask.height(); ++y) {
        for (int x = 0; x < mask.width(); ++x) {
            int floors = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    floors += old.at(x + dx, y + dy);
            mask.set(x, y, floors >= 5);
        }
    }
}

void fillGaps(Mask& mask, int least)
{
    const Mask old = mask;
    for (int y = 0; y < mask.height(); ++y)
        for (int x = 0; x < mask.width(); ++x)
            if (neighbours(old, {x, y}) >= least)
                mask.set(x, y, 1);
}

} // namespace dg
