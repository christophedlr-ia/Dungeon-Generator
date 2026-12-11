#include "dg/render/Ground.hpp"

#include "Parallel.hpp"
#include "dg/render/Noise.hpp"
#include "dg/render/Walls.hpp"

#include <cmath>
#include <thread>

namespace dg {

namespace {

// Cells drawn around the region, so that what lies outside has the right
// effects inside: walls fade over less than two cells.
constexpr int Margin = 3;

class Baker {
public:
    Baker(const Map& map, int tilePixels, const Rect& cells)
        : d(map)
        , walls(map)
        , region(cells)
        , tile(tilePixels)
        , ft(static_cast<float>(tilePixels))
        , faceHeight(tilePixels * 7 / 10)
        , seed(walls.seed())
    {
        const int x0 = std::max(0, cells.x - Margin), y0 = std::max(0, cells.y - Margin);
        const int x1 = std::min(map.width(), cells.x + cells.w + Margin), y1 = std::min(map.height(), cells.y + cells.h + Margin);
        left = x0 * tile, top = y0 * tile;
        width = (x1 - x0) * tile, height = (y1 - y0) * tile;
        int last = -1;
        for (const Room& room : map.rooms)
            last = std::max(last, room.id);
        rooms.assign(static_cast<std::size_t>(last + 1), nullptr);
        for (const Room& room : map.rooms)
            rooms[static_cast<std::size_t>(room.id)] = &room;
    }

    GroundImage run()
    {
        buildMask();
        distances();
        GroundImage image{region, tile, region.w * tile, region.h * tile, {}};
        image.rgba.resize(static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height) * 4);
        parallelRows(image.height, [&](int y) {
            for (int x = 0; x < image.width; ++x) {
                const int px = x + region.x * tile - left, py = y + region.y * tile - top; // in the baked area
                const Rgb c = surface(px, py);
                // Deep rock fades out.
                const float rock = solid[at(px, py)] ? smoothstep(0.2f, 1.4f, static_cast<float>(toFloor[at(px, py)]) / 3.f / ft) : 0.f;
                std::uint8_t* p = &image.rgba[(static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)) * 4];
                const float out[4] = {c.r, c.g, c.b, rock};
                for (int i = 0; i < 4; ++i)
                    p[i] = static_cast<std::uint8_t>(std::clamp(out[i], 0.f, 1.f) * 255.f);
            }
        });
        return image;
    }

private:
    const Map& d;
    const Walls walls;
    const Rect region;
    const int tile;
    const float ft;
    const int faceHeight;
    const std::uint32_t seed;
    int left, top, width, height; // baked area, in pixels
    std::vector<const Room*> rooms; // by id

    std::vector<std::uint8_t> solid;
    std::vector<std::uint16_t> toSolid, toFloor; // chamfer distances, 3 units per pixel
    std::vector<std::uint8_t> below;             // pixels down to the floor, 255 when far

    std::size_t at(int x, int y) const { return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x); }

    void buildMask()
    {
        solid.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 1);
        parallelRows(height, [&](int y) {
            const float v = (static_cast<float>(y + top) + 0.5f) / ft;
            for (int x = 0; x < width; ++x)
                solid[at(x, y)] = walls.solid((static_cast<float>(x + left) + 0.5f) / ft, v);
        });
    }

    std::vector<std::uint16_t> chamfer(std::uint8_t target) const
    {
        constexpr int Far = 60000;
        std::vector<std::uint16_t> dist(solid.size());
        for (std::size_t i = 0; i < solid.size(); ++i)
            dist[i] = solid[i] == target ? 0 : Far;
        const auto relax = [&](int x, int y, int dx, int dy, int cost) {
            const int nx = x + dx, ny = y + dy;
            if (nx >= 0 && ny >= 0 && nx < width && ny < height)
                dist[at(x, y)] = static_cast<std::uint16_t>(std::min<int>(dist[at(x, y)], dist[at(nx, ny)] + cost));
        };
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                relax(x, y, -1, 0, 3), relax(x, y, 0, -1, 3), relax(x, y, -1, -1, 4), relax(x, y, 1, -1, 4);
            }
        for (int y = height - 1; y >= 0; --y)
            for (int x = width - 1; x >= 0; --x) {
                relax(x, y, 1, 0, 3), relax(x, y, 0, 1, 3), relax(x, y, 1, 1, 4), relax(x, y, -1, 1, 4);
            }
        return dist;
    }

    void distances()
    {
        {
            std::jthread other([&] { toSolid = chamfer(1); });
            toFloor = chamfer(0);
        }
        below.assign(solid.size(), 255);
        for (int y = height - 2; y >= 0; --y)
            for (int x = 0; x < width; ++x)
                if (solid[at(x, y)]) {
                    const int under = solid[at(x, y + 1)] ? below[at(x, y + 1)] : 0;
                    below[at(x, y)] = static_cast<std::uint8_t>(std::min(255, under + 1));
                }
    }

    // --- Surfaces -------------------------------------------------------------

    Rgb surface(int px, int py) const
    {
        const std::size_t i = at(px, py);
        const float u = (static_cast<float>(px + left) + 0.5f) / ft, v = (static_cast<float>(py + top) + 0.5f) / ft;
        if (!solid[i])
            return floor(u, v, static_cast<float>(toSolid[i]) / 3.f / ft);
        const float away = static_cast<float>(toFloor[i]) / 3.f / ft;
        if (away > 1.6f)
            return Void;

        // Nearest floor decides between masonry and natural rock.
        bool natural = false;
        for (int dy = 0; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int x = static_cast<int>(u) + dx, y = static_cast<int>(v) + dy;
                natural = natural || (d.isFloor(x, y) && d.smoothness[d.index(x, y)] == 2);
            }
        const int down = below[i];
        if (down <= faceHeight)
            return face(u, v, static_cast<float>(down) / static_cast<float>(faceHeight), natural);
        return cap(u, v, away, down, natural);
    }

    Rgb floor(float u, float v, float wall) const
    {
        // Rounded walls overflow on rock cells: borrow a neighbouring floor.
        int cx = static_cast<int>(u), cy = static_cast<int>(v);
        if (!d.isFloor(cx, cy)) {
            for (const Point o : {Point{1, 0}, Point{-1, 0}, Point{0, 1}, Point{0, -1}, Point{1, 1}, Point{-1, 1}, Point{1, -1}, Point{-1, -1}})
                if (d.isFloor(cx + o.x, cy + o.y)) {
                    cx += o.x, cy += o.y;
                    break;
                }
        }
        const int roomId = d.roomAt(cx, cy);
        const Room* room = roomId >= 0 ? rooms[static_cast<std::size_t>(roomId)] : nullptr;
        const bool natural = d.inside(cx, cy) && d.smoothness[d.index(cx, cy)] == 2;

        const float grime = fbm(u * 0.55f, v * 0.55f, seed + 5, 4), fine = fbm(u * 6.f, v * 6.f, seed + 6, 2);
        Rgb c;
        if (natural)
            c = earth(u, v);
        else if (!room)
            c = stone(voronoi(u * 2.3f, v * 2.3f, seed + 1), {0.50f, 0.45f, 0.40f}, 0.16f);
        else
            c = roomFloor(*room, u, v);

        c = c * (0.72f + 0.5f * grime) * (0.85f + 0.3f * fine);
        // Cracks, then moss in the damp areas.
        const float crack = std::abs(fbm(u * 1.3f, v * 1.3f, seed + 9, 3) - 0.5f);
        if (crack < 0.011f && grime > 0.5f)
            c = c * 0.45f;
        const float moss = smoothstep(0.60f, 0.75f, fbm(u * 0.8f + 40.f, v * 0.8f, seed + 12, 3));
        c = mix(c, Rgb{0.20f, 0.27f, 0.13f} * (0.6f + 0.8f * fine), moss * 0.6f);

        const float wet = bilinear(u, v, [&](int x, int y) { return d.inside(x, y) && d.water[d.index(x, y)] ? 1.f : 0.f; }) + (fine - 0.5f) * 0.12f;
        if (wet > 0.35f) {
            const float depth = smoothstep(0.42f, 0.9f, wet);
            const float ripple = std::abs(fbm(u * 1.8f, v * 2.6f, seed + 21, 3) - 0.5f);
            Rgb water = mix(Rgb{0.16f, 0.30f, 0.30f}, Rgb{0.05f, 0.12f, 0.15f}, depth);
            if (ripple < 0.02f)
                water = water * 2.f + Rgb{0.04f, 0.08f, 0.08f};
            c = wet < 0.42f ? c * 0.45f : mix(c * 0.4f, water, 0.55f + 0.45f * depth);
        }
        // Shadow at the foot of the walls.
        return c * (0.38f + 0.62f * smoothstep(0.f, 0.75f, wall));
    }

    static Rgb stone(Stone s, Rgb base, float joint)
    {
        const float shade = 0.8f + 0.4f * static_cast<float>(s.id % 256u) / 255.f;
        const float hue = (static_cast<float>((s.id >> 9) % 256u) / 255.f - 0.5f) * 0.08f;
        const Rgb c{base.r * shade + hue * 0.5f, base.g * shade, base.b * shade - hue * 0.5f};
        return c * mix(0.35f, 1.f, smoothstep(joint * 0.25f, joint, s.edge));
    }

    Rgb earth(float u, float v) const
    {
        const float n = fbm(u * 2.5f, v * 2.5f, seed + 31, 4);
        Rgb c = mix(Rgb{0.30f, 0.25f, 0.22f}, Rgb{0.50f, 0.44f, 0.40f}, n);
        const Stone pebble = voronoi(u * 3.f, v * 3.f, seed + 33);
        if (pebble.id % 5u == 0 && pebble.edge > 0.25f)
            c = c * (1.15f + 0.3f * pebble.edge);
        return c;
    }

    Rgb roomFloor(const Room& room, float u, float v) const
    {
        Rgb base;
        switch (room.role) {
        case Role::Boss: base = {0.46f, 0.34f, 0.35f}; break;
        case Role::Treasure: base = {0.54f, 0.48f, 0.38f}; break;
        case Role::Crypt: base = {0.40f, 0.44f, 0.41f}; break;
        case Role::Library: base = {0.48f, 0.37f, 0.28f}; break;
        case Role::Ritual: base = {0.40f, 0.36f, 0.47f}; break;
        case Role::Ossuary: base = {0.50f, 0.46f, 0.39f}; break;
        case Role::Flooded: base = {0.36f, 0.43f, 0.43f}; break;
        default: base = {0.48f, 0.46f, 0.47f}; break;
        }

        // Hand-cut stones: nothing is perfectly straight.
        u += (fbm(u * 1.4f, v * 1.4f, seed + 2, 2) - 0.5f) * 0.12f;
        v += (fbm(u * 1.4f, v * 1.4f, seed + 3, 2) - 0.5f) * 0.12f;

        if (room.role == Role::Library) { // planks
            const float row = std::floor(v * 3.f), x = u + cellValue(static_cast<int>(row), 3, seed) * 3.f, plank = std::floor(x / 2.2f);
            const float ey = std::abs(v * 3.f - row - 0.5f), ex = std::abs(x / 2.2f - plank - 0.5f);
            const float joint = std::min((0.5f - ey) * 1.f, (0.5f - ex) * 6.f);
            const float grain = noise(u * 2.f, v * 24.f, seed + 4);
            return base * (0.7f + 0.3f * cellValue(static_cast<int>(plank), static_cast<int>(row), seed) + 0.25f * grain) * mix(0.35f, 1.f, smoothstep(0.02f, 0.12f, joint));
        }

        float x = u, y = v, w = 1.f, h = 1.f;
        switch (hashCell(room.id, 5, seed) % 3u) {
        case 0: // running bond
            h = 0.75f, w = 1.25f;
            x += cellValue(static_cast<int>(std::floor(y / h)), 8, seed) * w;
            break;
        case 1: // large checkered slabs
            break;
        default: // rough paving
            return stone(voronoi(u * 1.25f, v * 1.25f, seed + 7), base, 0.10f);
        }
        const int ix = static_cast<int>(std::floor(x / w)), iy = static_cast<int>(std::floor(y / h));
        const float lx = (x / w - static_cast<float>(ix)) * w, ly = (y / h - static_cast<float>(iy)) * h;
        const float edge = std::min(std::min(lx, w - lx), std::min(ly, h - ly));
        if (w == 1.f && (ix + iy) % 2 == 0)
            base = base * 0.78f;
        Rgb c = stone({edge, hashCell(ix, iy, seed + 8)}, base, 0.06f);
        // Bevel lit from the top left.
        if (edge > 0.03f && edge < 0.09f)
            c = c * (std::min(lx, ly) < 0.09f ? 1.18f : 0.8f);
        return c;
    }

    // Vertical side of a wall; t goes from the floor (0) to the top (1).
    Rgb face(float u, float v, float t, bool natural) const
    {
        Rgb c;
        if (natural) {
            const float n = fbm(u * 3.5f, v * 1.8f, seed + 41, 4);
            c = mix(Rgb{0.18f, 0.15f, 0.15f}, Rgb{0.52f, 0.46f, 0.43f}, smoothstep(0.25f, 0.75f, n));
        } else {
            const float rows = t * 3.f, row = std::floor(rows);
            const float x = u * 1.6f + cellValue(static_cast<int>(row), static_cast<int>(v), seed + 42) * 0.8f + row * 0.5f, col = std::floor(x);
            const float edge = std::min(0.5f - std::abs(x - col - 0.5f), (0.5f - std::abs(rows - row - 0.5f)) * 0.6f);
            c = stone({edge, hashCell(static_cast<int>(col), static_cast<int>(row) + static_cast<int>(v) * 7, seed + 43)}, {0.50f, 0.46f, 0.47f}, 0.09f);
            c = c * (0.8f + 0.4f * fbm(u * 5.f, v * 5.f, seed + 44, 2));
        }
        const float damp = smoothstep(0.45f, 0.f, t) * fbm(u * 1.5f, 3.f, seed + 45, 2);
        c = mix(c, Rgb{0.14f, 0.19f, 0.11f}, damp * 0.8f);
        if (t > 0.9f)
            c = c * 1.5f; // worn edge
        return c * (0.55f + 0.5f * t);
    }

    Rgb cap(float u, float v, float away, int down, bool natural) const
    {
        const float n = fbm(u * 4.f, v * 4.f, seed + 51, 3);
        Rgb c = Rgb{0.19f, 0.175f, 0.21f} * (0.6f + 0.7f * n);
        if (!natural)
            c = c * mix(0.6f, 1.f, smoothstep(0.02f, 0.1f, voronoi(u * 1.5f, v * 1.5f, seed + 52).edge));
        const bool rim = away < 0.08f || down <= faceHeight + 2;
        return rim ? c * 2.1f : c;
    }
};

} // namespace

GroundImage bakeGround(const Map& map, int tile, const Rect& cells)
{
    const int x0 = std::clamp(cells.x, 0, map.width()), y0 = std::clamp(cells.y, 0, map.height());
    const int x1 = std::clamp(cells.x + cells.w, x0, map.width()), y1 = std::clamp(cells.y + cells.h, y0, map.height());
    return Baker(map, tile, {x0, y0, x1 - x0, y1 - y0}).run();
}

GroundImage bakeGround(const Map& map, int tile)
{
    return bakeGround(map, tile, {0, 0, map.width(), map.height()});
}

} // namespace dg
