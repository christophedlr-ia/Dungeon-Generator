#pragma once

#include "dg/algo/Mask.hpp"
#include "dg/core/Rng.hpp"

#include <algorithm>
#include <vector>

namespace dg {

struct Particle {
    Point node;
    int parent = -1; // particle it froze against, -1 for the first one
    bool tip = true; // nothing froze against it
};

// Diffusion-limited aggregation: particles wander at random and freeze as soon
// as they touch the cluster, which grows branches like a coral. The first one
// lies in the middle. `onFreeze(const Particle&)` is called for each of them.
template <typename OnFreeze>
std::vector<Particle> aggregate(int columns, int rows, int count, Rng& rng, OnFreeze&& onFreeze)
{
    std::vector<Particle> cluster;
    Grid<int> frozen(columns, rows, -1);
    const auto freeze = [&](Point node, int parent) {
        frozen[node] = static_cast<int>(cluster.size());
        cluster.push_back({node, parent});
        if (parent >= 0)
            cluster[static_cast<std::size_t>(parent)].tip = false;
        onFreeze(cluster.back());
    };
    const auto wanted = std::min(static_cast<std::size_t>(std::max(0, count)), frozen.size());
    if (wanted == 0)
        return cluster;
    freeze({columns / 2, rows / 2}, -1);
    while (cluster.size() < wanted) {
        Point p{rng.range(0, columns - 1), rng.range(0, rows - 1)};
        if (frozen[p] >= 0)
            continue;
        for (;;) {
            std::vector<int> touched;
            for (const Point dir : Directions)
                if (const int other = frozen.at(p.x + dir.x, p.y + dir.y, -1); other >= 0)
                    touched.push_back(other);
            if (!touched.empty()) {
                freeze(p, rng.pick(touched));
                break;
            }
            const Point dir = Directions[rng.range(0, 3)];
            p = {std::clamp(p.x + dir.x, 0, columns - 1), std::clamp(p.y + dir.y, 0, rows - 1)};
        }
    }
    return cluster;
}

// Same over a mask: drops grains which stick to what is already set. A grain
// may land on another one.
void growCluster(Mask& mask, int grains, Rng& rng);

} // namespace dg
