#pragma once

#include "gen/Dungeon.hpp"

#include <SFML/Graphics.hpp>

#include <vector>

namespace dg {

// Everything that moves above the baked dungeon: flames, mist, embers.
class Effects {
public:
    Effects();

    void update(float dt);
    // In dungeon pixels, within the map view.
    void drawWorld(sf::RenderTarget& target, const Dungeon& dungeon, float tile) const;
    // In screen pixels, over the map area.
    void drawScreen(sf::RenderTarget& target, const sf::FloatRect& area) const;

private:
    struct Ember {
        float x, y, speed, phase, size;
    };

    sf::Texture m_glow, m_mist, m_vignette;
    std::vector<Ember> m_embers;
    float m_time = 0.f;
};

} // namespace dg
