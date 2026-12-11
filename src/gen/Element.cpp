#include "gen/Element.hpp"

#include "dg/algo/Walk.hpp"
#include "gen/Shapes.hpp"
#include "gen/Steps.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <utility>

namespace dg {

namespace {

Mask turned(const Mask& mask, int turns, bool mirrored)
{
    Mask out = mask;
    if (mirrored)
        for (int y = 0; y < mask.height(); ++y)
            for (int x = 0; x < mask.width(); ++x)
                out[{x, y}] = mask[{mask.width() - 1 - x, y}];
    for (; turns > 0; --turns) {
        Mask next(out.height(), out.width());
        for (int y = 0; y < out.height(); ++y)
            for (int x = 0; x < out.width(); ++x)
                next[{out.height() - 1 - y, x}] = out[{x, y}];
        out = std::move(next);
    }
    return out;
}

Point turned(Point p, int turns, bool mirrored)
{
    if (mirrored)
        p.x = -p.x;
    for (; turns > 0; --turns)
        p = {-p.y, p.x};
    return p;
}

// A convex polygon: the box, its sides cut at random.
Mask polygon(int w, int h, Rng& rng)
{
    static constexpr Point compass[] = {{1000, 0}, {924, 383}, {707, 707}, {383, 924}, {0, 1000}, {-383, 924}, {-707, 707}, {-924, 383},
        {-1000, 0}, {-924, -383}, {-707, -707}, {-383, -924}, {0, -1000}, {383, -924}, {707, -707}, {924, -383}};
    Mask out(w, h, 1);
    const int first = rng.range(0, 15), sides = rng.range(5, 7);
    for (int i = 0; i < sides; ++i) {
        const Point side = compass[(first + i * 16 / sides) % 16];
        const int reach = rng.range(750, 950);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                if ((2 * x + 1 - w) * 1000 / w * side.x + (2 * y + 1 - h) * 1000 / h * side.y > reach * 1000)
                    out[{x, y}] = 0;
    }
    return out;
}

// Hollowed out by a drunkard, like the rooms of the random walk.
Mask ragged(int w, int h, Rng& rng)
{
    Mask out(w, h);
    out.fill(w / 2 - 1, h / 2 - 1, 3, 3, 1);
    int dug = 9;
    for (int walk = 0; walk < 2000 && dug < w * h * 6 / 10; ++walk)
        randomWalk({w / 2, h / 2}, 2 * (w + h), rng, [&](Point p) { return out.inside(p.x, p.y); }, [&](Point p) { dug += !std::exchange(out[p], std::uint8_t{1}); });
    fillGaps(out, 3);
    return out;
}

// May change the shape, like buildShape().
Mask roomMask(Shape& shape, int w, int h, Rng& rng)
{
    if (std::min(w, h) < (shape == Shape::Ring ? 7 : 5))
        shape = Shape::Rectangle;
    Mask out(w, h);
    switch (shape) {
    case Shape::Polygon: return polygon(w, h, rng);
    case Shape::Ragged: return ragged(w, h, rng);
    // These two must not choose their own orientation.
    case Shape::Corner:
        out.fill(0, 0, w, h, 1);
        out.fill(w / 2, 0, w - w / 2, h / 2, 0);
        return out;
    case Shape::Tee: {
        const int bar = std::max(2, h / 3), stem = std::max(2, w / 3);
        out.fill(0, 0, w, bar, 1);
        out.fill((w - stem) / 2, 0, stem, h, 1);
        return out;
    }
    case Shape::Cave:
        // Small ones do not always come out.
        for (int tries = 0; tries < 10; ++tries) {
            Shape got = shape;
            out = buildShape(got, w, h, rng);
            if (got == shape)
                return out;
        }
        shape = Shape::Rectangle;
        return out;
    default: return buildShape(shape, w, h, rng);
    }
}

// Straight ahead from the end of the path.
void advance(std::vector<Point>& path, Point step, int count)
{
    for (; count > 0; --count)
        path.push_back({path.back().x + step.x, path.back().y + step.y});
}

// Ways through the middle of the corridor, heading for the right.
std::vector<std::vector<Point>> corridorPaths(CorridorShape shape, int length, int width, Rng& rng)
{
    // The width spills over both ends.
    const int steps = std::max(length - width + 1, 1) - 1;
    constexpr Point right{1, 0}, down{0, 1};
    std::vector<Point> main{{0, 0}}, branch;
    switch (shape) {
    case CorridorShape::Straight:
        advance(main, right, steps);
        break;
    case CorridorShape::Bend:
        advance(main, right, std::max(width, steps / 2));
        advance(main, down, std::max(width, steps - steps / 2));
        break;
    case CorridorShape::Offset:
        advance(main, right, std::max(width, steps / 3));
        advance(main, down, std::max(width + 1, steps - 2 * (steps / 3)));
        advance(main, right, std::max(width, steps / 3));
        break;
    case CorridorShape::Tee:
    case CorridorShape::Cross: {
        const int half = std::max(width, steps / 2);
        advance(main, right, 2 * half);
        branch.push_back({half, shape == CorridorShape::Cross ? -half : 0});
        advance(branch, down, shape == CorridorShape::Cross ? 2 * half : half);
        break;
    }
    case CorridorShape::Winding: {
        Point side = rng.chance(50) ? down : Point{0, -1};
        for (int left = std::max(steps, 1); left > 0;) {
            const int ahead = std::min(left, rng.range(1, 3) + width);
            advance(main, right, ahead);
            left -= ahead;
            const int aside = std::min(left, rng.range(1, 4));
            advance(main, side, aside);
            left -= aside;
            if (rng.chance(60))
                side.y = -side.y;
        }
        break;
    }
    }
    std::vector<std::vector<Point>> out{std::move(main)};
    if (!branch.empty())
        out.push_back(std::move(branch));
    return out;
}

// Decorates it, names the dungeon it may begin, and crops it.
Dungeon finished(Dungeon& d, std::uint64_t hash)
{
    Rng furniture(hash, "furniture"), name(hash, "name");
    furnish(d, furniture);
    d.name = dungeonName(Algorithm::Partition, name);
    return cropped(d);
}

// A corridor without any torch would hardly show on the map.
void lightUp(Dungeon& d, CorridorKind kind)
{
    const bool natural = kind == CorridorKind::Natural;
    for (const Corridor& c : d.corridors)
        for (std::size_t i = std::min<std::size_t>(2, c.path.size() / 2); i < c.path.size(); ++i) {
            const float x = static_cast<float>(c.path[i].x) + 0.5f, y = static_cast<float>(c.path[i].y) + 0.5f;
            if (std::any_of(d.lights.begin(), d.lights.end(), [&](const Light& l) { return std::hypot(l.x - x, l.y - y) < 6.f; }))
                continue;
            d.props.push_back({natural ? PropKind::Mushroom : PropKind::Candle, x, y, 1.f, 0.f, static_cast<std::uint32_t>(i)});
            if (natural)
                d.lights.push_back({LightKind::Glow, x, y, 4.5f, 0.16f, 0.62f, 0.66f});
            else
                d.lights.push_back({LightKind::Candle, x, y - 0.2f, 5.f, 1.12f, 0.68f, 0.36f});
        }
}

} // namespace

Dungeon generateRoom(const RoomRequest& request)
{
    const std::uint64_t hash = hashText(request.text + "/room");
    Rng layout(hash, "layout");
    const int w = std::clamp(request.width, 3, MostRoomSide), h = std::clamp(request.height, 3, MostRoomSide);
    Shape shape = request.shape;
    const Mask mask = turned(roomMask(shape, w, h, layout), request.turns % 4, request.mirrored);

    constexpr int Margin = 5;
    Dungeon d;
    d.resize(mask.width() + 2 * Margin, mask.height() + 2 * Margin);
    // A single piece, whatever the shape.
    auto parts = components(mask);
    auto& cells = *std::max_element(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.size() < b.size(); });
    for (Point& p : cells)
        p = {p.x + Margin, p.y + Margin};
    addRoom(d, std::move(cells), shape);
    d.rooms.front().role = request.role;
    return finished(d, hash);
}

Dungeon generateCorridor(const CorridorRequest& request)
{
    const std::uint64_t hash = hashText(request.text + "/corridor");
    Rng layout(hash, "layout");
    const int length = std::clamp(request.length, 1, MostCorridorLength), width = std::clamp(request.width, 1, MostCorridorWidth);

    // Large enough for any of them, whichever way it goes.
    const int reach = length + 5 * width + 20;
    Dungeon d;
    d.resize(2 * reach, 2 * reach);
    for (const std::vector<Point>& way : corridorPaths(request.shape, length, width, layout)) {
        Corridor c;
        c.from = c.to = -1;
        c.width = width;
        for (const Point p : way) {
            const Point q = turned(p, request.turns % 4, request.mirrored);
            c.path.push_back({q.x + reach, q.y + reach});
        }
        c.id = static_cast<int>(d.corridors.size());
        carveCorridor(d, c, false);
        d.corridors.push_back(std::move(c));
    }
    for (int y = 0; y < d.height(); ++y)
        for (int x = 0; x < d.width(); ++x)
            if (d.isFloor(x, y))
                d.smoothness[{x, y}] = static_cast<std::uint8_t>(request.kind);
    Dungeon out = finished(d, hash);
    lightUp(out, request.kind);
    return out;
}

const char* label(CorridorKind kind)
{
    static const char* const names[] = {"Taillé", "Arrondi", "Naturel"};
    static_assert(std::size(names) == CorridorKindCount);
    return names[static_cast<int>(kind)];
}

const char* label(CorridorShape shape)
{
    static const char* const names[] = {"Droit", "Coude", "Baïonnette", "Té", "Croix", "Sinueux"};
    static_assert(std::size(names) == CorridorShapeCount);
    return names[static_cast<int>(shape)];
}

} // namespace dg
