#include "dg/render/Draft.hpp"

#include "check.hpp"
#include "sample.hpp"

#include <algorithm>

using namespace dg;

namespace {

constexpr int Tile = 16;

bool sane(const Sprite& s)
{
    return s.rgba.size() == static_cast<std::size_t>(s.width) * static_cast<std::size_t>(s.height) * 4;
}

bool same(const Sprite& a, const Sprite& b)
{
    return a.left == b.left && a.top == b.top && a.width == b.width && a.rgba == b.rgba;
}

} // namespace

int main()
{
    for (int kind = 0; kind < PropKindCount; ++kind)
        for (const float size : {0.8f, 1.f, 2.3f}) {
            const Prop prop{static_cast<PropKind>(kind), 12.4f, 7.7f, size, 1.f, 123456u};
            const Sprite s = paintSprite(prop, Tile);
            CHECK(s.width > 0 && s.height > 0 && sane(s) && sane(paintGlow(prop, Tile)));
            // Nothing is cut by the sides of the canvas, 2 cells away at least.
            const int reach = static_cast<int>(std::max(2.f, 1.6f * size + 0.5f) + 0.999f) * Tile;
            CHECK(s.left > -reach && s.top > -reach && s.left + s.width < reach && s.top + s.height < reach);
            // The same look makes the same sprite.
            CHECK(same(s, paintSprite(looksOf(prop), Tile)));
        }
    CHECK(paintGlow({PropKind::RuneCircle, 0, 0, 2.3f, 0, 1}, Tile).width > 0 && paintGlow({PropKind::Barrel, 0, 0, 1.f, 0, 1}, Tile).width == 0);
    const Prop a{PropKind::Barrel, 1, 1, 1.f, 2.f, 3}, b{PropKind::Barrel, 5, 5, 1.f, 4.f, 6};
    CHECK(same(paintSprite(looksOf(a), Tile), paintSprite(looksOf(b), Tile)));

    for (const bool alongX : {true, false})
        for (const bool iron : {true, false})
            for (int span = 1; span <= 3; ++span)
                CHECK(paintSprite(Door{{4, 4}, span, alongX, iron}, Tile).width > 0);

    const Map map = sampleMap();
    const Draft bare = prepare(map, {}, {}, Tile);
    CHECK(bare.doorSprites.size() == 1 && bare.props.empty());
    CHECK(bare.light.pixels() == LightMap(map, Daylight).pixels());
    const Draft full = prepare(map, {a, b}, {Light{}}, Tile);
    CHECK(full.props.size() == 2 && full.props[1].prop.x == 5.f && full.props[1].sprite.width > 0);
    CHECK(full.light.pixels() != bare.light.pixels());
    return failures ? 1 : 0;
}
