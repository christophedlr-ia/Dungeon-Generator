#include "render/Baker.hpp"

#include "render/Painter.hpp"
#include "render/Props.hpp"

#include <atomic>
#include <thread>

namespace dg {

namespace {

constexpr Rgb Void{0.030f, 0.026f, 0.042f};
constexpr int LightDetail = 8; // light samples per cell

// Splits rows among the available cores.
template <typename F>
void parallelRows(int rows, F&& work)
{
    const unsigned count = std::clamp(std::thread::hardware_concurrency(), 1u, 16u);
    std::atomic<int> next{0};
    std::vector<std::jthread> threads;
    for (unsigned i = 0; i < count; ++i)
        threads.emplace_back([&] {
            constexpr int Chunk = 16;
            for (int from = next.fetch_add(Chunk); from < rows; from = next.fetch_add(Chunk))
                for (int y = from; y < std::min(rows, from + Chunk); ++y)
                    work(y);
        });
}

class Baker {
public:
    Baker(const Dungeon& dungeon, int tilePixels)
        : d(dungeon)
        , tile(tilePixels)
        , ft(static_cast<float>(tilePixels))
        , width(dungeon.width() * tilePixels)
        , height(dungeon.height() * tilePixels)
        , faceHeight(tilePixels * 7 / 10)
        , seed(static_cast<std::uint32_t>(dungeon.seed.hash()))
    {
    }

    BakedImage run()
    {
        buildMask();
        distances();
        lighting();

        BakedImage image{tile, width, height, {}};
        image.rgba.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4, 255);
        parallelRows(height, [&](int y) {
            for (int x = 0; x < width; ++x)
                store(image, x, y, surface(x, y));
        });

        Painter painter(image.rgba, width, height, tile, Painter::Mode::Blend);
        // Flat things first, then everything from back to front.
        std::vector<const Prop*> order;
        for (const Prop& p : d.props)
            order.push_back(&p);
        const auto depth = [](const Prop* p) {
            const bool flat = p->kind == PropKind::Carpet || p->kind == PropKind::Blood || p->kind == PropKind::RuneCircle;
            return flat ? -1.f : p->y;
        };
        std::stable_sort(order.begin(), order.end(), [&](const Prop* a, const Prop* b) { return depth(a) < depth(b); });
        for (const Door& door : d.doors)
            paintDoor(painter, door);
        for (const Prop* p : order)
            paintProp(painter, *p);

        parallelRows(height, [&](int y) {
            for (int x = 0; x < width; ++x)
                applyLight(image, x, y);
        });
        Painter emissive(image.rgba, width, height, tile, Painter::Mode::Add);
        for (const Prop& p : d.props)
            paintEmissive(emissive, p);
        return image;
    }

private:
    const Dungeon& d;
    const int tile;
    const float ft;
    const int width, height;
    const int faceHeight;
    const std::uint32_t seed;

    std::vector<std::uint8_t> solid;
    std::vector<std::uint16_t> toSolid, toFloor; // chamfer distances, 3 units per pixel
    std::vector<std::uint8_t> below;             // pixels down to the floor, 255 when far
    std::vector<Rgb> light;
    int lightW = 0, lightH = 0;

    std::size_t at(int x, int y) const { return static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x); }

    static void store(BakedImage& image, int x, int y, Rgb c)
    {
        std::uint8_t* p = &image.rgba[(static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)) * 4];
        p[0] = static_cast<std::uint8_t>(std::clamp(c.r, 0.f, 1.f) * 255.f);
        p[1] = static_cast<std::uint8_t>(std::clamp(c.g, 0.f, 1.f) * 255.f);
        p[2] = static_cast<std::uint8_t>(std::clamp(c.b, 0.f, 1.f) * 255.f);
    }

    // Bilinear blend of a per-cell value, sampled at cell centres.
    template <typename F>
    float blend(float u, float v, F&& value) const
    {
        const float fx = std::floor(u - 0.5f), fy = std::floor(v - 0.5f), tx = u - 0.5f - fx, ty = v - 0.5f - fy;
        const int x = static_cast<int>(fx), y = static_cast<int>(fy);
        return mix(mix(value(x, y), value(x + 1, y), tx), mix(value(x, y + 1), value(x + 1, y + 1), tx), ty);
    }

    // Square cells become rounded or ragged walls where the room asks for it.
    void buildMask()
    {
        solid.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 1);
        parallelRows(height, [&](int py) {
            const float v = (static_cast<float>(py) + 0.5f) / ft;
            for (int px = 0; px < width; ++px) {
                const float u = (static_cast<float>(px) + 0.5f) / ft;
                const int cx = static_cast<int>(std::floor(u - 0.5f)), cy = static_cast<int>(std::floor(v - 0.5f));
                int smooth = 0, floors = 0;
                for (int j = 0; j < 2; ++j)
                    for (int i = 0; i < 2; ++i)
                        if (d.isFloor(cx + i, cy + j)) {
                            ++floors;
                            smooth = std::max<int>(smooth, d.smoothness[d.index(cx + i, cy + j)]);
                        }
                bool rock = floors == 0;
                if (floors > 0 && floors < 4) {
                    if (smooth == 0) {
                        rock = !d.isFloor(px / tile, py / tile);
                    } else {
                        const float s = blend(u, v, [&](int x, int y) { return d.isFloor(x, y) ? 0.f : 1.f; });
                        rock = s + (fbm(u * 2.2f, v * 2.2f, seed, 3) - 0.5f) * (smooth == 2 ? 0.7f : 0.06f) > 0.52f;
                    }
                }
                solid[at(px, py)] = rock;
            }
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

    // --- Lighting -------------------------------------------------------------

    // Walls stop the light, except for the surface which receives it.
    bool visible(float x0, float y0, float x1, float y1) const
    {
        const float dx = x1 - x0, dy = y1 - y0, length = std::hypot(dx, dy);
        const float step = 0.2f;
        for (float t = step; t < length - 0.75f; t += step) {
            const int px = static_cast<int>((x0 + dx * t / length) * ft), py = static_cast<int>((y0 + dy * t / length) * ft);
            if (px < 0 || py < 0 || px >= width || py >= height || solid[at(px, py)])
                return false;
        }
        return true;
    }

    void lighting()
    {
        lightW = d.width() * LightDetail;
        lightH = d.height() * LightDetail;
        light.assign(static_cast<std::size_t>(lightW) * static_cast<std::size_t>(lightH), Rgb{0.23f, 0.24f, 0.34f});
        parallelRows(lightH, [&](int ly) {
            const float y = (static_cast<float>(ly) + 0.5f) / LightDetail;
            for (const Light& l : d.lights) {
                // The flame hangs on a wall: the rays start from the floor in front of it.
                const float sy = d.isFloor(static_cast<int>(l.x), static_cast<int>(l.y)) ? l.y : std::floor(l.y) + 1.1f;
                if (std::abs(y - sy) >= l.radius)
                    continue;
                const int from = std::max(0, static_cast<int>((l.x - l.radius) * LightDetail)), to = std::min(lightW - 1, static_cast<int>((l.x + l.radius) * LightDetail));
                for (int lx = from; lx <= to; ++lx) {
                    const float x = (static_cast<float>(lx) + 0.5f) / LightDetail;
                    const float dist = std::hypot(x - l.x, y - sy) / l.radius;
                    if (dist >= 1.f || !visible(l.x, sy, x, y))
                        continue;
                    const float k = (1.f - dist) * (1.f - dist) * 1.25f;
                    Rgb& out = light[static_cast<std::size_t>(ly) * static_cast<std::size_t>(lightW) + static_cast<std::size_t>(lx)];
                    out = out + Rgb{l.r, l.g, l.b} * k;
                }
            }
        });
    }

    Rgb lightAt(int px, int py) const
    {
        const float u = (static_cast<float>(px) + 0.5f) / ft * LightDetail - 0.5f, v = (static_cast<float>(py) + 0.5f) / ft * LightDetail - 0.5f;
        const int x = std::clamp(static_cast<int>(u), 0, lightW - 2), y = std::clamp(static_cast<int>(v), 0, lightH - 2);
        const float tx = std::clamp(u - static_cast<float>(x), 0.f, 1.f), ty = std::clamp(v - static_cast<float>(y), 0.f, 1.f);
        const auto get = [&](int i, int j) { return light[static_cast<std::size_t>(j) * static_cast<std::size_t>(lightW) + static_cast<std::size_t>(i)]; };
        return mix(mix(get(x, y), get(x + 1, y), tx), mix(get(x, y + 1), get(x + 1, y + 1), tx), ty);
    }

    void applyLight(BakedImage& image, int px, int py) const
    {
        const std::uint8_t* p = &image.rgba[at(px, py) * 4];
        const Rgb albedo{static_cast<float>(p[0]) / 255.f, static_cast<float>(p[1]) / 255.f, static_cast<float>(p[2]) / 255.f};
        // Deep rock keeps its own colour.
        const float inRock = solid[at(px, py)] ? smoothstep(0.2f, 1.4f, static_cast<float>(toFloor[at(px, py)]) / 3.f / ft) : 0.f;
        // Walls get the light of the floor at their foot.
        const int under = below[at(px, py)];
        const int foot = solid[at(px, py)] && under <= tile ? std::min(height - 1, py + under + tile / 8) : py;
        Rgb c = mix(albedo * lightAt(px, foot), Void, inRock);
        // Soft shoulder rather than clipping next to the flames.
        const auto tone = [](float v) { return v < 0.7f ? v : 0.7f + 0.3f * (1.f - std::exp(-(v - 0.7f) / 0.3f)); };
        store(image, px, py, {tone(c.r), tone(c.g), tone(c.b)});
    }

    // --- Surfaces -------------------------------------------------------------

    Rgb surface(int px, int py) const
    {
        const std::size_t i = at(px, py);
        const float u = (static_cast<float>(px) + 0.5f) / ft, v = (static_cast<float>(py) + 0.5f) / ft;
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
        const Room* room = roomId >= 0 ? &d.rooms[static_cast<std::size_t>(roomId)] : nullptr;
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

        const float wet = blend(u, v, [&](int x, int y) { return d.inside(x, y) && d.water[d.index(x, y)] ? 1.f : 0.f; }) + (fine - 0.5f) * 0.12f;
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

BakedImage bake(const Dungeon& dungeon, int tile)
{
    return Baker(dungeon, tile).run();
}

} // namespace dg
