#include "dg/algo/Aggregation.hpp"

namespace dg {

void growCluster(Mask& mask, int grains, Rng& rng)
{
    // Nothing to stick to: the grains would wander forever.
    if (std::none_of(mask.begin(), mask.end(), [](std::uint8_t cell) { return cell != 0; }) || mask.size() < 2)
        return;
    for (; grains > 0; --grains) {
        Point p{rng.range(0, mask.width() - 1), rng.range(0, mask.height() - 1)};
        while (neighbours(mask, p) == 0) {
            const Point dir = Directions[rng.range(0, 3)];
            p = {std::clamp(p.x + dir.x, 0, mask.width() - 1), std::clamp(p.y + dir.y, 0, mask.height() - 1)};
        }
        mask[p] = 1;
    }
}

} // namespace dg
