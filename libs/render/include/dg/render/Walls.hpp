#pragma once

#include "dg/core/Rng.hpp"
#include "dg/map/Map.hpp"
#include "dg/render/Noise.hpp"

#include <cstdint>

namespace dg {

// Bilinear blend of a per-cell value, sampled at cell centres.
template <typename F>
float bilinear(float u, float v, F&& value)
{
    const float fx = std::floor(u - 0.5f), fy = std::floor(v - 0.5f), tx = u - 0.5f - fx, ty = v - 0.5f - fy;
    const int x = static_cast<int>(fx), y = static_cast<int>(fy);
    return mix(mix(value(x, y), value(x + 1, y), tx), mix(value(x, y + 1), value(x + 1, y + 1), tx), ty);
}

// Where the walls stand exactly: square cells become rounded or ragged walls
// where the map asks for it.
class Walls {
public:
    explicit Walls(const Map& map) : m_map(map), m_seed(drawingSeed(map)) {}

    // Of everything random in the drawing of a map. A map changed by hand gets
    // a star at the end of its code, but keeps its looks: only the cells which
    // have changed need drawing again.
    static std::uint32_t drawingSeed(const Map& map);

    // Coordinates in cells.
    bool solid(float u, float v) const;
    // Of everything random in the drawing.
    std::uint32_t seed() const { return m_seed; }

private:
    const Map& m_map;
    std::uint32_t m_seed;
};

} // namespace dg
