#pragma once

#include "dg/core/Rng.hpp"

#include <algorithm>
#include <cmath>

namespace dg {

struct Rgb {
    float r = 0, g = 0, b = 0;
};
constexpr Rgb operator+(Rgb a, Rgb b) { return {a.r + b.r, a.g + b.g, a.b + b.b}; }
constexpr Rgb operator*(Rgb a, float k) { return {a.r * k, a.g * k, a.b * k}; }
constexpr Rgb operator*(Rgb a, Rgb b) { return {a.r * b.r, a.g * b.g, a.b * b.b}; }
constexpr float mix(float a, float b, float t) { return a + (b - a) * t; }
constexpr Rgb mix(Rgb a, Rgb b, float t) { return {mix(a.r, b.r, t), mix(a.g, b.g, t), mix(a.b, b.b, t)}; }

inline float smoothstep(float lo, float hi, float x)
{
    const float t = std::clamp((x - lo) / (hi - lo), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// Value in [0, 1) attached to a lattice cell.
inline float cellValue(int x, int y, std::uint32_t seed)
{
    return static_cast<float>(hashCell(x, y, seed) >> 8) * (1.f / 16777216.f);
}

// Value noise in [0, 1). A positive period makes it tile.
inline float noise(float x, float y, std::uint32_t seed, int period = 0)
{
    const float fx = std::floor(x), fy = std::floor(y);
    const int ix = static_cast<int>(fx), iy = static_cast<int>(fy);
    float tx = x - fx, ty = y - fy;
    tx = tx * tx * (3.f - 2.f * tx);
    ty = ty * ty * (3.f - 2.f * ty);
    const auto v = [&](int cx, int cy) {
        return period > 0 ? cellValue(((cx % period) + period) % period, ((cy % period) + period) % period, seed) : cellValue(cx, cy, seed);
    };
    return mix(mix(v(ix, iy), v(ix + 1, iy), tx), mix(v(ix, iy + 1), v(ix + 1, iy + 1), tx), ty);
}

inline float fbm(float x, float y, std::uint32_t seed, int octaves, int period = 0)
{
    float sum = 0.f, amp = 0.5f, total = 0.f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * noise(x, y, seed + static_cast<std::uint32_t>(i) * 131u, period);
        total += amp;
        amp *= 0.5f;
        x *= 2.f;
        y *= 2.f;
        period *= 2;
    }
    return sum / total;
}

// Irregular stones: distance to the border between cells and stone identity.
struct Stone {
    float edge; // 0 on the joint
    std::uint32_t id;
};

inline Stone voronoi(float x, float y, std::uint32_t seed)
{
    const int ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    float d1 = 9.f, d2 = 9.f;
    std::uint32_t id = 0;
    for (int j = iy - 1; j <= iy + 1; ++j)
        for (int i = ix - 1; i <= ix + 1; ++i) {
            const std::uint32_t h = hashCell(i, j, seed);
            const float px = static_cast<float>(i) + 0.15f + 0.7f * static_cast<float>(h & 0xffffu) / 65536.f;
            const float py = static_cast<float>(j) + 0.15f + 0.7f * static_cast<float>(h >> 16) / 65536.f;
            const float d = std::hypot(px - x, py - y);
            if (d < d1)
                d2 = d1, d1 = d, id = h;
            else if (d < d2)
                d2 = d;
        }
    return {d2 - d1, id};
}

} // namespace dg
