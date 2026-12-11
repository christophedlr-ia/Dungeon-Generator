#include "render/Effects.hpp"

#include "render/Noise.hpp"

#include <cmath>
#include <cstdint>

namespace dg {

namespace {

// Texture whose pixels come from shade(u, v) -> colour, u and v in [0, 1].
template <typename F>
sf::Texture makeTexture(unsigned size, F&& shade)
{
    sf::Image image({size, size});
    for (unsigned y = 0; y < size; ++y)
        for (unsigned x = 0; x < size; ++x)
            image.setPixel({x, y}, shade((static_cast<float>(x) + 0.5f) / static_cast<float>(size), (static_cast<float>(y) + 0.5f) / static_cast<float>(size)));
    sf::Texture texture(image);
    texture.setSmooth(true);
    return texture;
}

std::uint8_t byte(float v)
{
    return static_cast<std::uint8_t>(std::clamp(v, 0.f, 1.f) * 255.f);
}

void quad(sf::VertexArray& va, sf::Vector2f center, sf::Vector2f half, sf::Color color, float texture)
{
    const sf::Vertex a{center + sf::Vector2f{-half.x, -half.y}, color, {0.f, 0.f}}, b{center + sf::Vector2f{half.x, -half.y}, color, {texture, 0.f}},
        c{center + half, color, {texture, texture}}, d{center + sf::Vector2f{-half.x, half.y}, color, {0.f, texture}};
    for (const sf::Vertex& v : {a, b, c, a, c, d})
        va.append(v);
}

} // namespace

Effects::Effects()
{
    m_glow = makeTexture(64, [](float u, float v) {
        const float t = std::max(0.f, 1.f - std::hypot(u - 0.5f, v - 0.5f) * 2.f);
        return sf::Color(255, 255, 255, byte(t * t));
    });
    m_mist = makeTexture(256, [](float u, float v) {
        return sf::Color(255, 255, 255, byte(smoothstep(0.38f, 0.8f, fbm(u * 6.f, v * 6.f, 3u, 5, 6))));
    });
    m_mist.setRepeated(true);
    m_vignette = makeTexture(256, [](float u, float v) {
        const float d = std::hypot(u - 0.5f, v - 0.5f) * 1.6f;
        return sf::Color(3, 2, 6, byte(0.85f * smoothstep(0.55f, 1.15f, d)));
    });

    Rng rng(1);
    for (int i = 0; i < 46; ++i)
        m_embers.push_back({rng.unit(), rng.unit(), rng.real(0.012f, 0.045f), rng.real(0.f, 6.28f), rng.real(1.2f, 3.2f)});
}

void Effects::update(float dt)
{
    m_time += dt;
}

void Effects::drawWorld(sf::RenderTarget& target, const Dungeon& dungeon, float tile) const
{
    sf::VertexArray flames(sf::PrimitiveType::Triangles);
    const auto color = [](const Light& l, float k) { return sf::Color(byte(l.r * k), byte(l.g * k), byte(l.b * k)); };
    int index = 0;
    for (const Light& l : dungeon.lights) {
        const float phase = static_cast<float>(++index) * 1.7f;
        const float flicker = 0.75f + 0.25f * std::sin(m_time * 9.f + phase) * std::sin(m_time * 5.3f + phase * 2.f);
        const sf::Vector2f p{l.x * tile, l.y * tile};
        if (l.kind == LightKind::Glow) {
            const float pulse = 0.16f + 0.06f * std::sin(m_time * 1.4f + phase);
            quad(flames, p, sf::Vector2f{1.f, 1.f} * (l.radius * tile * 0.5f), color(l, pulse), 64.f);
            continue;
        }
        const float scale = l.kind == LightKind::Candle ? 0.4f : 1.f;
        // Halo, then a few tongues which rise and shrink.
        quad(flames, p, sf::Vector2f{1.f, 1.f} * (l.radius * tile * (l.kind == LightKind::Candle ? 0.3f : 0.42f)), color(l, 0.22f * flicker), 64.f);
        for (int i = 0; i < 5; ++i) {
            const float life = std::fmod(m_time * 1.6f + phase + static_cast<float>(i) * 0.2f, 1.f);
            const sf::Vector2f at{p.x + std::sin(m_time * 6.f + phase + static_cast<float>(i) * 2.f) * 0.06f * tile * scale * life, p.y - life * 0.45f * tile * scale};
            const float size = (1.f - life) * 0.26f * tile * scale * (0.85f + 0.15f * flicker);
            quad(flames, at, {size * 0.8f, size * 1.25f}, color(l, 0.75f), 64.f);
        }
        quad(flames, p, sf::Vector2f{0.11f, 0.15f} * (tile * scale), sf::Color(255, 240, 200), 64.f);
    }
    sf::RenderStates states(sf::BlendAdd);
    states.texture = &m_glow;
    target.draw(flames, states);

    // Two layers of mist drifting apart.
    // Two dungeons wide: its border stays out of sight.
    const sf::Vector2f size = sf::Vector2f{static_cast<float>(dungeon.width()), static_cast<float>(dungeon.height())} * (2.f * tile);
    for (const float layer : {1.f, -1.6f}) {
        sf::RectangleShape mist(size);
        const float s = 0.22f * std::abs(layer);
        mist.setPosition(size * -0.25f);
        mist.setTexture(&m_mist);
        mist.setTextureRect({{static_cast<int>(m_time * 5.f * layer), static_cast<int>(m_time * 2.f)}, {static_cast<int>(size.x * s), static_cast<int>(size.y * s)}});
        mist.setFillColor(sf::Color(120, 125, 160, 22));
        target.draw(mist);
    }
}

void Effects::drawScreen(sf::RenderTarget& target, const sf::FloatRect& area) const
{
    sf::VertexArray embers(sf::PrimitiveType::Triangles);
    for (const Ember& e : m_embers) {
        const float y = e.y - m_time * e.speed, t = 1.f - (y - std::floor(y));
        const float x = e.x + 0.02f * std::sin(m_time * 0.7f + e.phase);
        const float alpha = std::sin(t * 3.14159f) * (0.55f + 0.45f * std::sin(m_time * 4.f + e.phase));
        quad(embers, {area.position.x + x * area.size.x, area.position.y + (1.f - t) * area.size.y}, sf::Vector2f{e.size, e.size},
            sf::Color(255, 130, 50, byte(std::max(0.f, alpha) * 0.8f)), 64.f);
    }
    sf::RenderStates states(sf::BlendAdd);
    states.texture = &m_glow;
    target.draw(embers, states);

    sf::RectangleShape vignette(area.size);
    vignette.setPosition(area.position);
    vignette.setTexture(&m_vignette);
    target.draw(vignette);
}

} // namespace dg
