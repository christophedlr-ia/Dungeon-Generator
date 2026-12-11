#include "dg/algo/Relief.hpp"

#include <algorithm>

namespace dg {

int perlin(int x, int y, int period, std::uint32_t seed)
{
    using Int = std::int64_t;
    static constexpr Point gradients[8] = {{10, 0}, {7, 7}, {0, 10}, {-7, 7}, {-10, 0}, {-7, -7}, {0, -10}, {7, -7}};
    constexpr Int One = 1024;
    const int lx = x / period, ly = y / period;
    const Int fx = (2 * (x % period) + 1) * One / (2 * period), fy = (2 * (y % period) + 1) * One / (2 * period);
    const auto corner = [&](int i, int j) -> Int {
        const Point g = gradients[hashCell(lx + i, ly + j, seed) % 8u];
        return g.x * (fx - i * One) + g.y * (fy - j * One);
    };
    const auto fade = [](Int t) { return t * t * t * (t * (6 * t - 15 * One) + 10 * One * One) / (One * One * One * One); };
    const auto lerp = [](Int a, Int b, Int t) { return a + (b - a) * t / One; };
    const Int u = fade(fx), v = fade(fy);
    return static_cast<int>(lerp(lerp(corner(0, 0), corner(1, 0), u), lerp(corner(0, 1), corner(1, 1), u), v));
}

int simplex(int x, int y, int scale, std::uint32_t seed)
{
    using Int = std::int64_t;
    static constexpr Point gradients[12] = {{10, 0}, {9, 5}, {5, 9}, {0, 10}, {-5, 9}, {-9, 5}, {-10, 0}, {-9, -5}, {-5, -9}, {0, -10}, {5, -9}, {9, -5}};
    constexpr Int One = 4096, Skew = 1499, Unskew = 866; // (sqrt(3) - 1) / 2 and (3 - sqrt(3)) / 6
    const Int px = x * One / scale, py = y * One / scale;
    const Int skewed = (px + py) * Skew / One;
    const Int i = (px + skewed) / One, j = (py + skewed) / One;
    // Position within the triangle, from its first corner.
    const Int x0 = px - i * One + (i + j) * Unskew, y0 = py - j * One + (i + j) * Unskew;

    const auto corner = [&](Int di, Int dj) -> Int {
        const Int dx = x0 - di * One + (di + dj) * Unskew, dy = y0 - dj * One + (di + dj) * Unskew;
        const Int t = One / 2 - (dx * dx + dy * dy) / One;
        if (t <= 0)
            return 0;
        const Point g = gradients[hashCell(static_cast<int>(i + di), static_cast<int>(j + dj), seed) % 12u];
        return t * t / One * t * t / One * (g.x * dx + g.y * dy) / One;
    };
    const bool lower = x0 > y0; // which half of the skewed square
    return static_cast<int>(corner(0, 0) + (lower ? corner(1, 0) : corner(0, 1)) + corner(1, 1));
}

Grid<int> diamondSquare(int width, int height, const Terrain& terrain, Rng& rng)
{
    const int lattice = terrain.lattice;
    const int w = (width + lattice - 1) / lattice * lattice + 1, h = (height + lattice - 1) / lattice * lattice + 1;
    Grid<int> out(w, h);
    for (int y = 0; y < h; y += lattice)
        for (int x = 0; x < w; x += lattice)
            out[{x, y}] = rng.range(-terrain.height, terrain.height);

    // Halves the lattice again and again: the middle of four points is their
    // mean, give or take a random amount which shrinks along with the lattice.
    int roughness = terrain.roughness;
    for (int half = lattice / 2; half > 0; half /= 2, roughness = roughness * terrain.decay / 100) {
        const auto settle = [&](int x, int y, const Point (&around)[4]) {
            int sum = 0, count = 0;
            for (const Point offset : around) {
                const int nx = x + offset.x * half, ny = y + offset.y * half;
                if (out.inside(nx, ny))
                    sum += out[{nx, ny}], ++count;
            }
            out[{x, y}] = sum / count + rng.range(-roughness, roughness);
        };
        static constexpr Point diagonals[4] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
        // Diamond step: the centre of each square.
        for (int y = half; y < h; y += 2 * half)
            for (int x = half; x < w; x += 2 * half)
                settle(x, y, diagonals);
        // Square step: the middle of each side.
        for (int y = 0; y < h; y += half)
            for (int x = y / half % 2 == 0 ? half : 0; x < w; x += 2 * half)
                settle(x, y, Directions);
    }
    return out;
}

int percentile(std::vector<int> values, int percent)
{
    const std::size_t rank = values.size() * static_cast<std::size_t>(percent) / 100;
    const auto nth = values.begin() + static_cast<std::ptrdiff_t>(rank);
    std::nth_element(values.begin(), nth, values.end());
    return *nth;
}

} // namespace dg
