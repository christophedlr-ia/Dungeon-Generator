#include "dg/render/Walls.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace dg {

std::uint32_t Walls::drawingSeed(const Map& map)
{
    std::string code = map.origin.code;
    while (!code.empty() && code.back() == '*')
        code.pop_back();
    return static_cast<std::uint32_t>(hashText(code));
}

bool Walls::solid(float u, float v) const
{
    const int cx = static_cast<int>(std::floor(u - 0.5f)), cy = static_cast<int>(std::floor(v - 0.5f));
    int smooth = 0, floors = 0;
    for (int j = 0; j < 2; ++j)
        for (int i = 0; i < 2; ++i)
            if (m_map.isFloor(cx + i, cy + j)) {
                ++floors;
                smooth = std::max<int>(smooth, m_map.smoothness[{cx + i, cy + j}]);
            }
    if (floors == 0 || floors == 4)
        return floors == 0;
    if (smooth == 0)
        return !m_map.isFloor(static_cast<int>(std::floor(u)), static_cast<int>(std::floor(v)));
    const float rock = bilinear(u, v, [&](int x, int y) { return m_map.isFloor(x, y) ? 0.f : 1.f; });
    return rock + (fbm(u * 2.2f, v * 2.2f, m_seed, 3) - 0.5f) * (smooth == 2 ? 0.7f : 0.06f) > 0.52f;
}

} // namespace dg
