#include "dg/render/Props.hpp"

#include <cmath>

namespace dg {

namespace {

constexpr Rgb Wood{0.36f, 0.22f, 0.13f}, DarkWood{0.22f, 0.13f, 0.08f}, Iron{0.26f, 0.27f, 0.31f}, Bone{0.78f, 0.72f, 0.58f},
    Gold{0.95f, 0.70f, 0.22f}, StoneGrey{0.46f, 0.44f, 0.46f}, Crimson{0.45f, 0.06f, 0.07f}, Black{0.04f, 0.03f, 0.05f};

float wave(std::uint32_t variant, int i)
{
    return cellValue(i, 17, variant);
}

void bone(Painter& p, float x, float y, float angle, float len)
{
    const float dx = std::cos(angle) * len, dy = std::sin(angle) * len;
    p.line(x - dx, y - dy + 0.03f, x + dx, y + dy + 0.03f, 0.08f, Black, 0.5f);
    p.line(x - dx, y - dy, x + dx, y + dy, 0.06f, Bone);
    for (const float s : {-1.f, 1.f})
        for (const float o : {-0.035f, 0.035f})
            p.ellipse(x + dx * s - std::sin(angle) * o, y + dy * s + std::cos(angle) * o, 0.045f, 0.045f, Bone);
}

void skull(Painter& p, float x, float y, float s)
{
    p.shadow(x, y + 0.06f * s, 0.24f * s, 0.2f * s);
    p.box(x, y + 0.12f * s, 0.085f * s, 0.07f * s, Bone * 0.85f, 0.03f);
    p.dome(x, y, 0.16f * s, 0.14f * s, Bone);
    p.ellipse(x - 0.065f * s, y + 0.03f * s, 0.042f * s, 0.045f * s, Black);
    p.ellipse(x + 0.065f * s, y + 0.03f * s, 0.042f * s, 0.045f * s, Black);
    p.ellipse(x, y + 0.09f * s, 0.018f * s, 0.026f * s, Black);
}

void boulder(Painter& p, const Prop& o)
{
    for (int i = 0; i < 5; ++i) {
        const float x = o.x + (wave(o.variant, i) - 0.5f) * 0.6f * o.size, y = o.y + (wave(o.variant, i + 9) - 0.5f) * 0.5f * o.size;
        const float r = (0.07f + 0.12f * wave(o.variant, i + 20)) * o.size;
        p.shadow(x + 0.03f, y + r * 0.6f, r * 1.4f, r);
        p.dome(x, y, r, r * 0.8f, StoneGrey * (0.8f + 0.3f * wave(o.variant, i + 30)));
    }
}

void chest(Painter& p, const Prop& o)
{
    const float s = o.size;
    p.shadow(o.x, o.y + 0.2f * s, 0.5f * s, 0.25f * s, 0.7f);
    p.box(o.x, o.y + 0.1f * s, 0.34f * s, 0.18f * s, Wood);
    p.box(o.x, o.y - 0.12f * s, 0.36f * s, 0.14f * s, Wood * 1.25f, 0.08f);
    p.box(o.x, o.y - 0.02f * s, 0.32f * s, 0.035f * s, Gold, 0.01f, 0.f, 0.f);
    for (const float dx : {-0.25f, 0.25f})
        p.box(o.x + dx * s, o.y, 0.035f * s, 0.27f * s, Iron, 0.01f, 0.f, 0.02f);
    p.box(o.x, o.y + 0.06f * s, 0.05f * s, 0.07f * s, Gold * 0.8f, 0.02f);
}

void gold(Painter& p, const Prop& o)
{
    p.shadow(o.x, o.y + 0.05f, 0.35f, 0.22f);
    for (int i = 0; i < 22; ++i) {
        const float a = wave(o.variant, i) * 6.283f, r = wave(o.variant, i + 40) * 0.3f * o.size;
        const float y = o.y + std::sin(a) * r * 0.6f - (0.3f - r) * 0.35f;
        p.dome(o.x + std::cos(a) * r, y, 0.05f, 0.04f, Gold * (0.85f + 0.4f * wave(o.variant, i + 80)));
    }
}

void sarcophagus(Painter& p, const Prop& o)
{
    p.shadow(o.x + 0.06f, o.y + 0.12f, 0.6f, 1.05f, 0.7f);
    p.box(o.x, o.y + 0.1f, 0.4f, 0.85f, StoneGrey * 0.6f, 0.06f);
    const bool open = o.variant % 4 == 0;
    if (open)
        p.box(o.x, o.y, 0.3f, 0.74f, Black, 0.05f, 0.f, 0.f);
    const float lx = open ? o.x + 0.22f : o.x, angle = open ? 0.18f : 0.f;
    p.box(lx, o.y, 0.36f, 0.82f, StoneGrey * 0.95f, 0.08f, angle);
    if (open) {
        skull(p, o.x - 0.2f, o.y - 0.45f, 0.8f);
    } else {
        // Recumbent figure.
        p.dome(o.x, o.y - 0.5f, 0.13f, 0.14f, StoneGrey * 1.25f);
        p.box(o.x, o.y + 0.12f, 0.17f, 0.44f, StoneGrey * 1.1f, 0.12f);
        p.line(o.x, o.y - 0.22f, o.x, o.y + 0.4f, 0.05f, StoneGrey * 0.5f);
        p.line(o.x - 0.12f, o.y - 0.1f, o.x + 0.12f, o.y - 0.1f, 0.05f, StoneGrey * 0.5f);
    }
}

void stairs(Painter& p, const Prop& o)
{
    p.box(o.x, o.y, 0.98f, 1.15f, StoneGrey * 0.75f, 0.05f);
    constexpr int steps = 7;
    for (int i = 0; i < steps; ++i) {
        const float t = static_cast<float>(i) / (steps - 1);
        const float y = o.y + 0.95f - 1.9f * t;
        p.box(o.x, y - 0.02f, 0.78f, 0.15f, StoneGrey * mix(1.25f, 0.06f, t), 0.01f, 0.f, 0.04f);
    }
    for (const float dx : {-0.88f, 0.88f})
        p.dome(o.x + dx, o.y + 1.05f, 0.16f, 0.16f, StoneGrey);
}

void carpet(Painter& p, const Prop& o)
{
    const float w = 0.75f, h = o.size;
    p.box(o.x, o.y + 0.3f, w, h, Gold * 0.55f, 0.02f, 0.f, 0.f);
    p.box(o.x, o.y + 0.3f, w - 0.07f, h - 0.07f, Crimson, 0.02f, 0.f, 0.f);
    p.box(o.x, o.y + 0.3f, w - 0.2f, h - 0.2f, Crimson * 0.7f, 0.02f, 0.f, 0.f);
}

void throne(Painter& p, const Prop& o)
{
    p.shadow(o.x, o.y + 0.5f, 0.85f, 0.5f, 0.8f);
    p.box(o.x, o.y + 0.35f, 0.75f, 0.28f, StoneGrey * 0.5f);
    p.box(o.x, o.y - 0.3f, 0.46f, 0.62f, Iron * 0.8f, 0.08f);
    // Spikes of the back.
    for (int i = -2; i <= 2; ++i) {
        const float fx = static_cast<float>(i) * 0.2f, top = o.y - 1.25f + std::abs(fx) * 0.7f;
        p.line(o.x + fx, o.y - 0.8f, o.x + fx * 1.15f, top, 0.07f, Iron * 1.2f);
    }
    p.box(o.x, o.y - 0.35f, 0.32f, 0.42f, Crimson * 0.9f, 0.1f);
    skull(p, o.x, o.y - 0.82f, 1.1f);
    p.box(o.x, o.y + 0.22f, 0.36f, 0.16f, Crimson * 1.3f, 0.05f);
    for (const float dx : {-0.48f, 0.48f}) {
        p.box(o.x + dx, o.y + 0.12f, 0.09f, 0.3f, Iron);
        p.dome(o.x + dx, o.y - 0.16f, 0.12f, 0.11f, Gold * 0.7f);
    }
}

void bookshelf(Painter& p, const Prop& o)
{
    const float y = o.y - 0.5f;
    p.shadow(o.x, y + 0.45f, 0.6f, 0.25f, 0.7f);
    p.box(o.x, y, 0.49f, 0.48f, DarkWood, 0.02f);
    static constexpr Rgb covers[] = {{0.42f, 0.10f, 0.09f}, {0.14f, 0.24f, 0.18f}, {0.17f, 0.17f, 0.33f}, {0.42f, 0.32f, 0.13f}, {0.28f, 0.16f, 0.28f}};
    for (int row = 0; row < 3; ++row) {
        const float ry = y - 0.28f + static_cast<float>(row) * 0.29f;
        p.box(o.x, ry, 0.42f, 0.115f, Black, 0.f, 0.f, 0.f);
        float x = o.x - 0.4f;
        for (int i = 0; x < o.x + 0.36f; ++i) {
            const std::uint32_t h = hashCell(i, row, o.variant);
            const float w = 0.03f + 0.025f * static_cast<float>(h % 3), tall = 0.07f + 0.015f * static_cast<float>((h >> 4) % 3);
            if (h % 7 != 0)
                p.box(x + w, ry + 0.11f - tall, w, tall, covers[(h >> 8) % 5] * 1.3f, 0.01f, 0.f, 0.012f);
            x += 2.f * w + 0.01f;
        }
    }
}

void mushroom(Painter& p, const Prop& o)
{
    for (int i = 0; i < 4; ++i) {
        const float x = o.x + (wave(o.variant, i) - 0.5f) * 0.6f, y = o.y + (wave(o.variant, i + 5) - 0.5f) * 0.5f;
        const float s = 0.6f + 0.6f * wave(o.variant, i + 11);
        p.shadow(x, y + 0.04f, 0.14f * s, 0.07f * s);
        p.line(x, y, x, y - 0.14f * s, 0.06f * s, {0.6f, 0.65f, 0.6f});
        p.dome(x, y - 0.17f * s, 0.12f * s, 0.085f * s, {0.25f, 0.75f, 0.78f});
    }
}

void runes(Painter& p, const Prop& o, Rgb color, float alpha, float thickness)
{
    p.ring(o.x, o.y, o.size, thickness, color, alpha);
    p.ring(o.x, o.y, o.size * 0.82f, thickness * 0.7f, color, alpha);
    const auto corner = [&](int i, float r) {
        const float a = -1.5708f + static_cast<float>(i) * 1.256637f;
        return std::pair{o.x + std::cos(a) * r, o.y + std::sin(a) * r};
    };
    for (int i = 0; i < 5; ++i) {
        const auto [x0, y0] = corner(i, o.size * 0.82f);
        const auto [x1, y1] = corner(i + 2, o.size * 0.82f);
        p.line(x0, y0, x1, y1, thickness, color, alpha);
    }
    // Glyphs between both rings: random strokes.
    for (int i = 0; i < 18; ++i) {
        const float a = static_cast<float>(i) / 18.f * 6.2832f, r = o.size * 0.91f;
        const float x = o.x + std::cos(a) * r, y = o.y + std::sin(a) * r, t = wave(o.variant, i) * 3.14f, l = o.size * 0.05f;
        p.line(x - std::cos(t) * l, y - std::sin(t) * l, x + std::cos(t) * l, y + std::sin(t) * l, thickness * 0.8f, color, alpha);
    }
}

} // namespace

void paintDoor(Painter& p, const Door& door)
{
    const float span = static_cast<float>(door.span);
    const Rgb leaf = door.iron ? Iron : Wood;
    if (door.alongX) {
        const float x0 = static_cast<float>(door.pos.x), y = static_cast<float>(door.pos.y) + 0.35f, cx = x0 + span / 2;
        p.shadow(cx, y + 0.5f, span * 0.6f, 0.3f, 0.8f);
        p.box(cx, y - 0.03f, span / 2 + 0.04f, 0.55f, StoneGrey * 0.75f, 0.05f);
        p.box(cx, y + 0.04f, span / 2 - 0.1f, 0.48f, Black, 0.03f, 0.f, 0.f);
        const int planks = door.span * 4;
        const float w = (span - 0.2f) / static_cast<float>(planks);
        for (int i = 0; i < planks; ++i) {
            const float x = x0 + 0.1f + w * (static_cast<float>(i) + 0.5f);
            if (door.iron)
                p.line(x, y - 0.42f, x, y + 0.5f, 0.08f, Iron * 1.3f);
            else
                p.box(x, y + 0.05f, w / 2, 0.46f, leaf * (0.85f + 0.3f * wave(static_cast<std::uint32_t>(i * 7 + door.pos.x), door.pos.y)), 0.01f, 0.f, 0.02f);
        }
        for (const float dy : {-0.22f, 0.28f})
            p.box(cx, y + dy, span / 2 - 0.1f, 0.045f, Iron, 0.01f, 0.f, 0.02f);
        p.dome(cx + (door.span > 1 ? 0.1f : 0.2f), y + 0.05f, 0.05f, 0.05f, Gold * 0.8f);
    } else {
        const float y0 = static_cast<float>(door.pos.y), x = static_cast<float>(door.pos.x) + 0.5f, cy = y0 + span / 2 - 0.1f;
        p.shadow(x + 0.1f, cy + 0.1f, 0.35f, span * 0.6f, 0.7f);
        p.box(x, cy, 0.13f, span / 2, leaf, 0.02f);
        for (int i = 0; i < door.span * 2; ++i)
            p.box(x, y0 + 0.15f + static_cast<float>(i) * 0.5f, 0.15f, 0.05f, Iron * 1.2f, 0.01f, 0.f, 0.02f);
        for (const float y : {y0 - 0.1f, y0 + span - 0.08f})
            p.box(x, y, 0.22f, 0.13f, StoneGrey * 0.9f, 0.04f);
    }
}

void paintProp(Painter& p, const Prop& o)
{
    const float s = o.size;
    switch (o.kind) {
    case PropKind::Stairs: stairs(p, o); break;
    case PropKind::Throne: throne(p, o); break;
    case PropKind::Carpet: carpet(p, o); break;
    case PropKind::Sarcophagus: sarcophagus(p, o); break;
    case PropKind::Chest: chest(p, o); break;
    case PropKind::Gold: gold(p, o); break;
    case PropKind::Bookshelf: bookshelf(p, o); break;
    case PropKind::Mushroom: mushroom(p, o); break;
    case PropKind::Rubble: boulder(p, o); break;
    case PropKind::Skull: skull(p, o.x, o.y, s); break;
    case PropKind::RuneCircle:
        p.ellipse(o.x, o.y, s * 1.08f, s * 1.08f, Black, 0.45f);
        runes(p, o, {0.35f, 0.08f, 0.10f}, 0.9f, 0.09f);
        break;
    case PropKind::Pillar:
        p.shadow(o.x + 0.1f, o.y + 0.25f, 0.6f, 0.42f, 0.8f);
        p.box(o.x, o.y + 0.22f, 0.36f, 0.2f, StoneGrey * 0.6f, 0.05f);
        p.box(o.x, o.y - 0.12f, 0.26f, 0.42f, StoneGrey * 0.75f, 0.04f, 0.f, 0.1f);
        p.box(o.x, o.y - 0.55f, 0.36f, 0.14f, StoneGrey * 0.95f, 0.04f);
        p.dome(o.x, o.y - 0.64f, 0.27f, 0.14f, StoneGrey * 0.7f);
        break;
    case PropKind::Table:
        p.shadow(o.x + 0.5f, o.y + 0.3f, 1.f, 0.45f, 0.7f);
        p.box(o.x + 0.5f, o.y + 0.12f, 0.85f, 0.32f, DarkWood, 0.03f);
        p.box(o.x + 0.5f, o.y, 0.9f, 0.32f, Wood, 0.03f);
        p.box(o.x + 0.2f, o.y - 0.02f, 0.2f, 0.14f, {0.75f, 0.66f, 0.46f}, 0.01f, 0.15f, 0.02f);
        p.line(o.x + 0.2f, o.y - 0.16f, o.x + 0.2f, o.y + 0.12f, 0.025f, DarkWood);
        break;
    case PropKind::Bones:
        for (int i = 0; i < 4; ++i)
            bone(p, o.x + (wave(o.variant, i) - 0.5f) * 0.5f, o.y + (wave(o.variant, i + 5) - 0.5f) * 0.5f, o.angle + wave(o.variant, i + 9) * 6.28f, 0.16f * s);
        break;
    case PropKind::Barrel:
        p.shadow(o.x + 0.06f, o.y + 0.2f, 0.45f, 0.3f, 0.7f);
        p.box(o.x, o.y, 0.28f, 0.36f, Wood, 0.14f, 0.f, 0.07f);
        for (const float dy : {-0.15f, 0.17f})
            p.box(o.x, o.y + dy, 0.285f, 0.035f, Iron, 0.01f, 0.f, 0.f);
        p.ellipse(o.x, o.y - 0.31f, 0.22f, 0.1f, Wood * 1.35f);
        p.ellipse(o.x, o.y - 0.31f, 0.17f, 0.07f, DarkWood * 1.3f);
        break;
    case PropKind::Crate: {
        const float a = (o.angle / 6.283f - 0.5f) * 0.5f;
        p.shadow(o.x + 0.06f, o.y + 0.12f, 0.5f, 0.45f, 0.7f);
        p.box(o.x, o.y, 0.34f * s, 0.34f * s, Wood * 0.8f, 0.02f, a);
        p.box(o.x, o.y, 0.24f * s, 0.24f * s, Wood * 1.15f, 0.01f, a, 0.02f);
        p.line(o.x - 0.2f, o.y - 0.2f, o.x + 0.2f, o.y + 0.2f, 0.08f, DarkWood * 1.3f);
        break;
    }
    case PropKind::Blood:
        for (int i = 0; i < 9; ++i) {
            const float a = wave(o.variant, i) * 6.283f, r = wave(o.variant, i + 20) * 0.4f * s, k = (0.04f + 0.2f * wave(o.variant, i + 40)) * s * (1.f - r);
            p.ellipse(o.x + std::cos(a) * r, o.y + std::sin(a) * r, k, k * 0.8f, {0.24f, 0.025f, 0.03f}, 0.55f);
        }
        break;
    case PropKind::Web:
        for (int i = 0; i <= 3; ++i) {
            const float a = static_cast<float>(i) / 3.f * 1.5708f, cx = std::cos(a) * s, sy = std::sin(a);
            p.line(o.x, o.y, o.x + cx * 0.75f, o.y + sy * 0.75f, 0.02f, {0.75f, 0.75f, 0.8f}, 0.4f);
            if (i < 3)
                for (const float r : {0.25f, 0.45f, 0.65f}) {
                    const float b = a + 0.5236f;
                    p.line(o.x + cx * r, o.y + sy * r, o.x + std::cos(b) * s * r, o.y + std::sin(b) * r, 0.02f, {0.75f, 0.75f, 0.8f}, 0.35f);
                }
        }
        break;
    case PropKind::Stalagmite:
        for (int i = 0; i < 3; ++i) {
            const float x = o.x + (static_cast<float>(i) - 1.f) * 0.24f, h = (0.4f + 0.5f * wave(o.variant, i)) * s, y = o.y + 0.15f * wave(o.variant, i + 5);
            p.shadow(x + 0.04f, y + 0.22f, 0.24f, 0.13f);
            p.area(x, y, 0.17f, h, [&](float dx, float dy, Rgb& c) {
                const float t = std::clamp((dy + h) / (h + 0.22f), 0.f, 1.f);
                c = Rgb{0.42f, 0.38f, 0.38f} * ((dx < 0.f ? 1.2f : 0.7f) * p.grain(x + dx, y + dy));
                return dy > 0.22f ? 0.f : p.cover(std::abs(dx) - 0.16f * t);
            });
        }
        break;
    case PropKind::Candle:
        p.ellipse(o.x, o.y + 0.04f, 0.11f, 0.05f, {0.6f, 0.55f, 0.42f});
        p.box(o.x, o.y - 0.05f, 0.05f, 0.11f, {0.85f, 0.8f, 0.65f}, 0.02f, 0.f, 0.02f);
        break;
    case PropKind::Brazier:
        p.shadow(o.x, o.y + 0.28f, 0.4f, 0.22f, 0.8f);
        for (const float dx : {-0.2f, 0.f, 0.2f})
            p.line(o.x + dx * 0.6f, o.y, o.x + dx * 1.2f, o.y + 0.36f, 0.06f, Iron * 0.8f);
        p.dome(o.x, o.y + 0.02f, 0.28f, 0.19f, Iron * 1.2f);
        p.ellipse(o.x, o.y - 0.06f, 0.24f, 0.1f, Black);
        break;
    case PropKind::Torch:
        p.box(o.x, o.y + 0.1f, 0.07f, 0.07f, Iron, 0.02f);
        p.line(o.x, o.y + 0.14f, o.x, o.y - 0.08f, 0.08f, Wood);
        break;
    case PropKind::Banner: {
        static constexpr Rgb cloths[] = {{0.42f, 0.06f, 0.08f}, {0.18f, 0.11f, 0.28f}, {0.10f, 0.20f, 0.17f}};
        const Rgb cloth = cloths[o.variant % 3];
        p.line(o.x - 0.3f, o.y - 0.3f, o.x + 0.3f, o.y - 0.3f, 0.06f, Iron);
        p.area(o.x, o.y, 0.26f, 0.45f, [&](float dx, float dy, Rgb& c) {
            c = cloth * ((1.f + 0.35f * std::sin(dx * 22.f)) * p.grain(o.x + dx, o.y + dy) * 1.2f);
            const float bottom = 0.3f + 0.12f * std::abs(std::abs(dx) / 0.26f - 0.5f); // torn edge
            return dy < -0.3f ? 0.f : p.cover(std::max(std::abs(dx) - 0.24f, dy - bottom));
        });
        p.ring(o.x, o.y - 0.02f, 0.11f, 0.04f, Gold * 0.7f);
        break;
    }
    }
}

void paintEmissive(Painter& p, const Prop& o)
{
    if (o.kind == PropKind::RuneCircle) {
        p.glow(o.x, o.y, o.size * 1.5f, {0.45f, 0.10f, 0.8f}, 0.35f);
        runes(p, o, {0.75f, 0.25f, 1.f}, 0.55f, 0.06f);
    } else if (o.kind == PropKind::Mushroom) {
        p.glow(o.x, o.y - 0.1f, 0.7f, {0.1f, 0.55f, 0.6f}, 0.3f);
    } else if (o.kind == PropKind::Gold || o.kind == PropKind::Chest) {
        p.glow(o.x, o.y, 0.5f, {0.8f, 0.5f, 0.1f}, 0.14f);
    }
}

} // namespace dg
