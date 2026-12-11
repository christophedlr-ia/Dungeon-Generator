#include "dg/render/Sprite.hpp"

#include "dg/render/Painter.hpp"
#include "dg/render/Props.hpp"

#include <algorithm>
#include <cmath>

namespace dg {

namespace {

// Paints on a canvas which goes `reach` cells around the place, then keeps what
// has been painted.
template <typename F>
Sprite painted(int tile, int reach, Painter::Mode mode, F&& paint)
{
    const int side = 2 * reach * tile;
    std::vector<std::uint8_t> canvas(static_cast<std::size_t>(side) * static_cast<std::size_t>(side) * 4, 0);
    Painter painter(canvas, side, side, tile, mode, -reach, -reach);
    paint(painter);

    const auto pixel = [&](int x, int y) { return &canvas[(static_cast<std::size_t>(y) * static_cast<std::size_t>(side) + static_cast<std::size_t>(x)) * 4]; };
    int x0 = side, y0 = side, x1 = -1, y1 = -1;
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x) {
            const std::uint8_t* p = pixel(x, y);
            if (p[0] | p[1] | p[2] | p[3])
                x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
        }
    Sprite out;
    if (x1 < 0)
        return out;
    out.left = x0 - reach * tile, out.top = y0 - reach * tile;
    out.width = x1 - x0 + 1, out.height = y1 - y0 + 1;
    for (int y = y0; y <= y1; ++y)
        out.rgba.insert(out.rgba.end(), pixel(x0, y), pixel(x0, y) + out.width * 4);
    return out;
}

int reachOf(const Prop& prop)
{
    return static_cast<int>(std::ceil(std::clamp(1.6f * prop.size + 0.5f, 2.f, 16.f)));
}

Prop atOrigin(Prop prop)
{
    prop.x = prop.y = 0.f;
    return prop;
}

} // namespace

Sprite paintSprite(const Prop& prop, int tile)
{
    return painted(tile, reachOf(prop), Painter::Mode::Blend, [&](Painter& p) { paintProp(p, atOrigin(prop)); });
}

Sprite paintGlow(const Prop& prop, int tile)
{
    switch (prop.kind) {
    case PropKind::RuneCircle:
    case PropKind::Mushroom:
    case PropKind::Gold:
    case PropKind::Chest: break;
    default: return {};
    }
    return painted(tile, reachOf(prop), Painter::Mode::Add, [&](Painter& p) { paintEmissive(p, atOrigin(prop)); });
}

Sprite paintSprite(const Door& door, int tile)
{
    const int reach = std::clamp(door.span, 1, 14) + 2;
    return painted(tile, reach, Painter::Mode::Blend, [&](Painter& p) {
        Door local = door;
        local.pos = {0, 0};
        paintDoor(p, local);
    });
}

Prop looksOf(const Prop& prop)
{
    Prop out = atOrigin(prop);
    switch (prop.kind) {
    case PropKind::Sarcophagus: out.variant %= 4, out.angle = 0.f; break;
    case PropKind::Banner: out.variant %= 3, out.angle = 0.f; break;
    case PropKind::Bones: break;
    case PropKind::Crate: out.variant = 0; break;
    case PropKind::Gold:
    case PropKind::Rubble:
    case PropKind::Bookshelf:
    case PropKind::Mushroom:
    case PropKind::RuneCircle:
    case PropKind::Blood:
    case PropKind::Stalagmite: out.angle = 0.f; break;
    default: out.variant = 0, out.angle = 0.f; break;
    }
    return out;
}

bool isFlat(PropKind kind)
{
    return kind == PropKind::Carpet || kind == PropKind::Blood || kind == PropKind::RuneCircle;
}

} // namespace dg
