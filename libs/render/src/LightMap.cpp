#include "dg/render/LightMap.hpp"

#include "Parallel.hpp"
#include "dg/render/Walls.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace dg {

namespace {

Rect overlap(const Rect& a, const Rect& b)
{
    const int x0 = std::max(a.x, b.x), y0 = std::max(a.y, b.y), x1 = std::min(a.x + a.w, b.x + b.w), y1 = std::min(a.y + a.h, b.y + b.h);
    return x1 > x0 && y1 > y0 ? Rect{x0, y0, x1 - x0, y1 - y0} : Rect{};
}

Rect around(const Rect& a, const Rect& b)
{
    if (a.w == 0 || b.w == 0)
        return a.w == 0 ? b : a;
    const int x0 = std::min(a.x, b.x), y0 = std::min(a.y, b.y), x1 = std::max(a.x + a.w, b.x + b.w), y1 = std::max(a.y + a.h, b.y + b.h);
    return {x0, y0, x1 - x0, y1 - y0};
}

Rect grown(const Rect& r, int by)
{
    return {r.x - by, r.y - by, r.w + 2 * by, r.h + 2 * by};
}

Rect scaled(const Rect& r, int by)
{
    return {r.x * by, r.y * by, r.w * by, r.h * by};
}

} // namespace

LightMap::LightMap(const Map& map, Rgb ambient)
    : m_width(map.width() * Detail)
    , m_height(map.height() * Detail)
    , m_ambient(ambient)
    , m_floor(map.width(), map.height())
    , m_solid(m_width, m_height, 1)
    , m_foot(m_width, m_height)
    , m_pixels(m_solid.size() * 4, 255)
{
    readWalls(map, {0, 0, map.width(), map.height()});
    compose({0, 0, m_width, m_height});
}

void LightMap::setAmbient(Rgb ambient)
{
    m_ambient = ambient;
    compose({0, 0, m_width, m_height});
}

void LightMap::set(int id, const Light& light)
{
    Patch patch = cast(light);
    Rect changed = patch.area;
    Patch& stored = m_patches[id];
    changed = around(changed, stored.area);
    stored = std::move(patch);
    compose(changed);
}

void LightMap::set(const std::vector<Light>& lights)
{
    std::vector<Patch> patches(lights.size());
    parallelRows(static_cast<int>(lights.size()), [&](int i) { patches[static_cast<std::size_t>(i)] = cast(lights[static_cast<std::size_t>(i)]); });
    m_patches.clear();
    for (std::size_t i = 0; i < patches.size(); ++i)
        m_patches[static_cast<int>(i)] = std::move(patches[i]);
    compose({0, 0, m_width, m_height});
}

void LightMap::remove(int id)
{
    const auto it = m_patches.find(id);
    if (it == m_patches.end())
        return;
    const Rect area = it->second.area;
    m_patches.erase(it);
    compose(area);
}

void LightMap::clear()
{
    m_patches.clear();
    compose({0, 0, m_width, m_height});
}

void LightMap::refresh(const Map& map, const Rect& cells)
{
    // Round walls spread over the cells around.
    const Rect touched = grown(cells, 1);
    readWalls(map, touched);
    Rect changed = grown(scaled(touched, Detail), Detail);
    for (auto& [id, patch] : m_patches)
        if (overlap(patch.area, scaled(touched, Detail)).w > 0) {
            patch = cast(patch.light);
            changed = around(changed, patch.area);
        }
    compose(changed);
}

Rect LightMap::takeChanges()
{
    return std::exchange(m_changes, {});
}

void LightMap::readWalls(const Map& map, const Rect& cells)
{
    const Rect inside = overlap(cells, {0, 0, map.width(), map.height()});
    for (int y = inside.y; y < inside.y + inside.h; ++y)
        for (int x = inside.x; x < inside.x + inside.w; ++x)
            m_floor[{x, y}] = map.isFloor(x, y);
    const Walls walls(map);
    const Rect area = scaled(inside, Detail);
    const auto middle = [](int sample) { return (static_cast<float>(sample) + 0.5f) / static_cast<float>(Detail); };
    parallelRows(area.h, [&](int row) {
        for (int x = area.x; x < area.x + area.w; ++x)
            m_solid[{x, area.y + row}] = walls.solid(middle(x), middle(area.y + row));
    });
    // Walls get the light of the floor at their foot, up to a cell below.
    for (int x = area.x; x < area.x + area.w; ++x)
        for (int y = std::max(0, area.y - Detail); y < area.y + area.h; ++y) {
            int under = 0;
            while (under <= Detail && y + under < m_height && m_solid[{x, y + under}])
                ++under;
            const bool foot = under > 0 && under <= Detail && y + under < m_height;
            m_foot[{x, y}] = static_cast<std::uint8_t>(foot ? std::min(under + 1, m_height - 1 - y) : 0);
        }
}

// Walls stop the light, except for the surface which receives it.
bool LightMap::visible(float x0, float y0, float x1, float y1) const
{
    const float dx = x1 - x0, dy = y1 - y0, length = std::hypot(dx, dy);
    const float step = 0.2f;
    for (float t = step; t < length - 0.75f; t += step) {
        const float x = (x0 + dx * t / length) * Detail, y = (y0 + dy * t / length) * Detail;
        if (m_solid.at(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)), 1))
            return false;
    }
    return true;
}

LightMap::Patch LightMap::cast(const Light& l) const
{
    Patch patch;
    patch.light = l;
    patch.color = {l.r, l.g, l.b};
    // Written so that NaN is refused.
    if (!(l.radius > 0.f && l.radius < 1000.f && std::abs(l.x) < 100000.f && std::abs(l.y) < 100000.f))
        return patch;
    // A flame may hang on a wall: the rays start from the floor in front of it.
    const float sy = m_floor.at(static_cast<int>(std::floor(l.x)), static_cast<int>(std::floor(l.y))) ? l.y : std::floor(l.y) + 1.1f;
    const auto sample = [](float cells) { return static_cast<int>(std::floor(cells * Detail)); };
    const int x0 = sample(l.x - l.radius), y0 = sample(sy - l.radius);
    patch.area = overlap({x0, y0, sample(l.x + l.radius) + 1 - x0, sample(sy + l.radius) + 1 - y0}, {0, 0, m_width, m_height});
    patch.glow.reserve(static_cast<std::size_t>(patch.area.w) * static_cast<std::size_t>(patch.area.h));
    for (int j = 0; j < patch.area.h; ++j)
        for (int i = 0; i < patch.area.w; ++i) {
            const float x = (static_cast<float>(patch.area.x + i) + 0.5f) / Detail, y = (static_cast<float>(patch.area.y + j) + 0.5f) / Detail;
            const float dist = std::hypot(x - l.x, y - sy) / l.radius;
            patch.glow.push_back(dist < 1.f && visible(l.x, sy, x, y) ? (1.f - dist) * (1.f - dist) * 1.25f : 0.f);
        }
    return patch;
}

void LightMap::compose(Rect area)
{
    if (area.w == 0)
        return;
    // Walls above show the light of the floors below.
    area.y -= Detail + 1, area.h += Detail + 1;
    area = overlap(area, {0, 0, m_width, m_height});
    if (area.w == 0)
        return;
    // Rows below may lend their light too.
    const Rect source = overlap({area.x, area.y, area.w, area.h + Detail + 1}, {0, 0, m_width, m_height});
    std::vector<Rgb> sum(static_cast<std::size_t>(source.w) * static_cast<std::size_t>(source.h), m_ambient);
    const auto at = [&](int x, int y) { return static_cast<std::size_t>(y - source.y) * static_cast<std::size_t>(source.w) + static_cast<std::size_t>(x - source.x); };
    for (const auto& [id, patch] : m_patches) {
        const Rect common = overlap(patch.area, source);
        for (int y = common.y; y < common.y + common.h; ++y) {
            const float* glow = &patch.glow[static_cast<std::size_t>(y - patch.area.y) * static_cast<std::size_t>(patch.area.w) + static_cast<std::size_t>(common.x - patch.area.x)];
            for (int x = common.x; x < common.x + common.w; ++x, ++glow)
                if (*glow > 0.f)
                    sum[at(x, y)] = sum[at(x, y)] + patch.color * *glow;
        }
    }
    const auto encode = [](float v) { return static_cast<std::uint8_t>(std::sqrt(std::clamp(v / Range, 0.f, 1.f)) * 255.f + 0.5f); };
    for (int y = area.y; y < area.y + area.h; ++y)
        for (int x = area.x; x < area.x + area.w; ++x) {
            const Rgb c = sum[at(x, y + m_foot[{x, y}])];
            std::uint8_t* p = &m_pixels[m_solid.index(x, y) * 4];
            p[0] = encode(c.r), p[1] = encode(c.g), p[2] = encode(c.b);
        }
    m_changes = around(m_changes, area);
}

} // namespace dg
