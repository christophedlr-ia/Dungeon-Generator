#include "gen/Shapes.hpp"

#include <algorithm>
#include <cstdlib>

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

void smoothCave(Mask& mask)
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

Shape randomShape(int w, int h, Rng& rng)
{
    const int small = std::min(w, h);
    std::vector<Shape> pool{Shape::Rectangle, Shape::Rectangle, Shape::Octagon};
    if (small >= 6)
        pool.insert(pool.end(), {Shape::Ellipse, Shape::Corner, Shape::Tee, Shape::Cross, Shape::Composite});
    if (small >= 7)
        pool.insert(pool.end(), {Shape::Diamond, Shape::Cave, Shape::Composite});
    if (small >= 9)
        pool.insert(pool.end(), {Shape::Ring, Shape::Cross});
    return rng.pick(pool);
}

Mask buildShape(Shape& shape, int w, int h, Rng& rng)
{
    Mask m(w, h);
    const auto eachCell = [&](auto&& test) {
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                m.set(x, y, test(x, y));
    };
    const auto inEllipse = [&](int x, int y) {
        const int dx = (2 * x + 1 - w) * h, dy = (2 * y + 1 - h) * w;
        return dx * dx + dy * dy <= w * w * h * h;
    };

    switch (shape) {
    case Shape::Rectangle:
    case Shape::Polygon: // these two come from their own layout, never from a box
    case Shape::Ragged:
        m.fill(0, 0, w, h, true);
        break;
    case Shape::Octagon: {
        const int cut = std::max(1, std::min(w, h) / 3);
        eachCell([&](int x, int y) { return std::min(x, w - 1 - x) + std::min(y, h - 1 - y) >= cut; });
        break;
    }
    case Shape::Ellipse:
        eachCell(inEllipse);
        break;
    case Shape::Diamond:
        eachCell([&](int x, int y) { return 4 * (std::abs(2 * x + 1 - w) * h + std::abs(2 * y + 1 - h) * w) <= 5 * w * h; });
        break;
    case Shape::Cross: {
        const int tx = rng.range(std::max(2, w / 3), std::max(2, w / 2)), ty = rng.range(std::max(2, h / 3), std::max(2, h / 2));
        m.fill((w - tx) / 2, 0, tx, h, true);
        m.fill(0, (h - ty) / 2, w, ty, true);
        break;
    }
    case Shape::Corner: {
        const int cw = rng.range(w / 3, w - 3), ch = rng.range(h / 3, h - 3);
        m.fill(0, 0, w, h, true);
        const int y = rng.chance(50) ? 0 : h - ch, x = rng.chance(50) ? 0 : w - cw;
        m.fill(x, y, cw, ch, false);
        break;
    }
    case Shape::Tee: {
        const int bar = std::max(3, h / 3), stem = std::max(2, w / 3);
        const bool up = rng.chance(50);
        m.fill(0, up ? 0 : h - bar, w, bar, true);
        m.fill((w - stem) / 2, 0, stem, h, true);
        break;
    }
    case Shape::Ring: {
        const bool round = rng.chance(60);
        const int t = std::max(3, std::min(w, h) / 3);
        eachCell([&](int x, int y) {
            if (round && !inEllipse(x, y))
                return false;
            if (x < t || y < t || x >= w - t || y >= h - t)
                return true;
            const int iw = w - 2 * t, ih = h - 2 * t;
            const int dx = (2 * x + 1 - w) * ih, dy = (2 * y + 1 - h) * iw;
            return round && dx * dx + dy * dy > iw * iw * ih * ih;
        });
        break;
    }
    case Shape::Composite:
        for (int i = rng.range(2, 3); i > 0; --i) {
            const int rw = rng.range(w / 2, w - 1), rh = rng.range(h / 2, h - 1);
            const int y = rng.range(0, h - rh), x = rng.range(0, w - rw);
            m.fill(x, y, rw, rh, true);
        }
        break;
    case Shape::Cave:
        eachCell([&](int x, int y) { return inEllipse(x, y) && rng.chance(68); });
        for (int i = 0; i < 4; ++i)
            smoothCave(m);
        break;
    }

    // Keep the largest connected part only.
    auto parts = components(m);
    const auto largest = std::max_element(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.size() < b.size(); });
    if (largest == parts.end() || largest->size() < 14) {
        shape = Shape::Rectangle;
        return Mask(w, h, 1);
    }
    Mask out(w, h);
    for (const Point p : *largest)
        out.set(p.x, p.y, true);
    return out;
}

} // namespace dg
