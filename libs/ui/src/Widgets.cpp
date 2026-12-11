#include "dg/ui/Widgets.hpp"

#include "dg/render/Noise.hpp"

#include <algorithm>
#include <stdexcept>

namespace dg {

void drawButton(sf::RenderTarget& target, const Fonts& fonts, const Button& b, sf::Vector2f mouse)
{
    const bool enabled = !b.enabled || b.enabled();
    const bool hover = enabled && b.rect.contains(mouse), active = enabled && b.active && b.active();
    const sf::Vector2f p = b.rect.position, s = b.rect.size;
    sf::Color top(46, 38, 40), bottom(24, 19, 22);
    if (b.primary && enabled)
        top = sf::Color(128, 26, 28), bottom = sf::Color(62, 10, 14);
    else if (active)
        top = sf::Color(96, 66, 32), bottom = sf::Color(52, 34, 18);
    if (hover) {
        top += sf::Color(26, 20, 16, 0);
        bottom += sf::Color(16, 12, 10, 0);
    }
    const sf::Vertex fill[] = {{p, top}, {{p.x + s.x, p.y}, top}, {{p.x, p.y + s.y}, bottom}, {p + s, bottom}};
    target.draw(fill, 4, sf::PrimitiveType::TriangleStrip);
    drawFrame(target, b.rect, hover || active ? theme::Gold : theme::Bronze);

    const float mark = b.badge.empty() ? 0.f : 26.f, room = s.x - mark;
    const sf::Font& font = b.primary ? fonts.title : fonts.bold;
    unsigned size = b.primary ? 28u : 16u;
    while (size > 10 && sf::Text(font, utf8(b.text), size).getLocalBounds().size.x > room - 4.f)
        --size;
    drawText(target, font, utf8(b.text), size, {p.x + room / 2.f, p.y + (s.y - static_cast<float>(size) * 1.32f) / 2.f},
        !enabled ? sf::Color(105, 96, 86) : active || b.primary || hover ? sf::Color(244, 220, 170) : theme::Text, Align::Center);
    if (!b.badge.empty()) {
        sf::RectangleShape rule({1.f, s.y - 10.f});
        rule.setPosition({p.x + room, p.y + 5.f});
        rule.setFillColor(theme::Bronze);
        target.draw(rule);
        drawText(target, fonts.bold, utf8(b.badge), 16, {p.x + room + mark / 2.f, p.y + (s.y - 16.f * 1.32f) / 2.f}, theme::Gold, Align::Center);
    }
}

void drawHeading(sf::RenderTarget& target, const Fonts& fonts, const std::string& text, sf::Vector2f position, float right)
{
    drawText(target, fonts.bold, utf8(text), 16, position, theme::Gold);
    const float from = position.x + 100.f;
    sf::RectangleShape rule({std::max(0.f, right - from), 1.f});
    rule.setPosition({from, position.y + 12.f});
    rule.setFillColor(sf::Color(112, 84, 48, 110));
    target.draw(rule);
}

void drawTooltip(sf::RenderTarget& target, const Fonts& fonts, sf::Vector2f mouse, const std::string& title, const std::string& detail)
{
    sf::Text a(fonts.bold, utf8(title), 18), b(fonts.regular, utf8(detail), 15);
    const sf::Vector2f size{std::max(a.getLocalBounds().size.x, b.getLocalBounds().size.x) + 28.f, detail.empty() ? 38.f : 60.f};
    const sf::Vector2f window = target.getView().getSize();
    sf::Vector2f p = mouse + sf::Vector2f{18.f, 18.f};
    p.x = std::min(p.x, window.x - size.x - 8.f);
    p.y = std::min(p.y, window.y - size.y - 8.f);
    drawBox(target, {p, size});
    drawText(target, fonts.bold, utf8(title), 18, p + sf::Vector2f{14.f, 7.f}, theme::Gold);
    drawText(target, fonts.regular, utf8(detail), 15, p + sf::Vector2f{14.f, 32.f}, theme::Text);
}

sf::Texture stoneTexture()
{
    constexpr unsigned w = 172, h = 256;
    sf::Image image({w, h});
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const float u = static_cast<float>(x), v = static_cast<float>(y);
            const float n = fbm(u * 0.03f, v * 0.03f, 9u, 5), edge = std::min({u, static_cast<float>(w) - u, 60.f}) / 60.f;
            const float k = (0.55f + 0.65f * n) * (0.6f + 0.4f * edge) + (cellValue(static_cast<int>(x), static_cast<int>(y), 4u) - 0.5f) * 0.06f;
            image.setPixel({x, y}, sf::Color(static_cast<std::uint8_t>(34.f * k), static_cast<std::uint8_t>(29.f * k), static_cast<std::uint8_t>(34.f * k)));
        }
    sf::Texture texture;
    if (!texture.loadFromImage(image))
        throw std::runtime_error("cannot create the panel texture");
    texture.setSmooth(true);
    return texture;
}

} // namespace dg
