#include "dg/algo/Voronoi.hpp"

#include <algorithm>

namespace dg {

Grid<int> voronoi(int width, int height, const Rect& area, const std::vector<Point>& sites)
{
    Grid<int> owners(width, height, -1);
    if (sites.empty())
        return owners;
    for (int y = area.y; y < area.y + area.h; ++y)
        for (int x = area.x; x < area.x + area.w; ++x) {
            const auto closest = std::min_element(sites.begin(), sites.end(),
                [&](Point a, Point b) { return distance2(a, {x, y}) < distance2(b, {x, y}); });
            owners.set(x, y, static_cast<int>(closest - sites.begin()));
        }
    return owners;
}

std::vector<Point> relaxed(const std::vector<Point>& sites, const Grid<int>& owners)
{
    std::vector<Point> sum(sites.size());
    std::vector<int> count(sites.size(), 0);
    for (int y = 0; y < owners.height(); ++y)
        for (int x = 0; x < owners.width(); ++x)
            if (const int owner = owners[{x, y}]; owner >= 0) {
                const auto o = static_cast<std::size_t>(owner);
                sum[o].x += x, sum[o].y += y, ++count[o];
            }
    std::vector<Point> out = sites;
    for (std::size_t i = 0; i < sites.size(); ++i)
        if (count[i] > 0)
            out[i] = {sum[i].x / count[i], sum[i].y / count[i]};
    return out;
}

} // namespace dg
