#include "app/Placement.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <utility>

namespace dg {

Placement::Placement(ElementDialog::Result result) : m_element(std::move(result.element)), m_mayTouch(result.mayTouch)
{
    // The floors and their walls only, with a golden edge.
    const GroundImage& ground = result.draft.ground;
    std::vector<std::uint8_t> pixels = ground.rgba;
    const auto shown = [&](int x, int y) {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (m_element.isFloor(x + dx, y + dy))
                    return true;
        return false;
    };
    constexpr int Edge = 2;
    for (int y = 0; y < m_element.height(); ++y)
        for (int x = 0; x < m_element.width(); ++x) {
            const bool inside = shown(x, y), floor = m_element.isFloor(x, y);
            const bool left = shown(x - 1, y), right = shown(x + 1, y), up = shown(x, y - 1), down = shown(x, y + 1);
            for (int v = 0; v < ground.tile; ++v)
                for (int u = 0; u < ground.tile; ++u) {
                    std::uint8_t* p = &pixels[static_cast<std::size_t>((y * ground.tile + v) * ground.width + x * ground.tile + u) * 4];
                    const bool edge = inside && ((u < Edge && !left) || (u >= ground.tile - Edge && !right) || (v < Edge && !up) || (v >= ground.tile - Edge && !down));
                    if (edge)
                        p[0] = p[1] = p[2] = 255;
                    else
                        for (int c = 0; c < 3; ++c)
                            p[c] = static_cast<std::uint8_t>(std::min(255, p[c] * 3 / 2 + (floor ? 40 : 0)));
                    p[3] = !inside ? 0 : edge ? 255 : floor ? 225 : 130;
                }
        }
    if (!m_picture.resize({static_cast<unsigned>(ground.width), static_cast<unsigned>(ground.height)}))
        throw std::runtime_error("cannot create a texture");
    m_picture.update(pixels.data());
    m_picture.setSmooth(true);
    (void)m_picture.generateMipmap();
}

void Placement::follow(const Map& map, sf::Vector2f cell)
{
    if (m_pinned)
        return;
    const Point at{static_cast<int>(std::floor(cell.x)) - m_element.width() / 2, static_cast<int>(std::floor(cell.y)) - m_element.height() / 2};
    if (std::exchange(m_placed, true) && at == m_at)
        return;
    m_at = at;
    m_fits = dg::fits(map, m_element, at, m_mayTouch);
}

void Placement::draw(sf::RenderTarget& target, sf::Vector2f corner, float cell, float time) const
{
    sf::Sprite sprite(m_picture);
    sprite.setPosition(corner);
    const float scale = cell * static_cast<float>(m_element.width()) / static_cast<float>(m_picture.getSize().x);
    sprite.setScale({scale, scale});
    const auto alpha = static_cast<std::uint8_t>(m_pinned ? 255.f : 215.f + 40.f * std::sin(time * 4.f));
    sprite.setColor(m_fits ? sf::Color(255, 226, 150, alpha) : sf::Color(255, 84, 70, alpha));
    target.draw(sprite);
}

} // namespace dg
