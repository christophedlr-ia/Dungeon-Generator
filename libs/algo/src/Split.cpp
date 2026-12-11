#include "dg/algo/Split.hpp"

#include <algorithm>

namespace dg {

std::pair<Rect, Rect> split(const Rect& area, int least, Rng& rng)
{
    const bool canX = area.w >= 2 * least, canY = area.h >= 2 * least;
    // Nearly square areas are cut either way.
    const bool splitX = canX && (!canY || area.w * 10 > area.h * 12 || (area.h * 10 <= area.w * 12 && rng.chance(50)));
    Rect first = area, second = area;
    if (splitX) {
        first.w = std::clamp(area.w * rng.range(36, 64) / 100, least, area.w - least);
        second.x += first.w, second.w -= first.w;
    } else {
        first.h = std::clamp(area.h * rng.range(36, 64) / 100, least, area.h - least);
        second.y += first.h, second.h -= first.h;
    }
    return {first, second};
}

} // namespace dg
