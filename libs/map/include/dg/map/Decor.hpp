#pragma once

#include <cstdint>

namespace dg {

// What can be set on a map: the common vocabulary of the editors which furnish
// or light it, and of the rendering.

enum class PropKind {
    Stairs, Throne, Carpet, Pillar, Sarcophagus, Chest, Gold, Bookshelf, Table, RuneCircle, Bones, Skull,
    Barrel, Crate, Rubble, Blood, Web, Mushroom, Stalagmite, Candle, Brazier, Torch, Banner
};
constexpr int PropKindCount = 23;

struct Prop {
    PropKind kind;
    float x = 0, y = 0;  // centre, in cells
    float size = 1.f;
    float angle = 0.f;
    std::uint32_t variant = 0;
    bool operator==(const Prop&) const = default;
};

enum class LightKind { Flame, Candle, Glow };

struct Light {
    LightKind kind = LightKind::Flame;
    float x = 0, y = 0;
    float radius = 5.f;
    float r = 1.f, g = 1.f, b = 1.f;
    bool operator==(const Light&) const = default;
};

} // namespace dg
