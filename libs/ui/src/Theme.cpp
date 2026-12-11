#include "dg/ui/Theme.hpp"

#include <cmath>
#include <stdexcept>
#include <system_error>

namespace dg {

namespace {

sf::Font loadFont(const std::filesystem::path& executable, const char* file)
{
    for (const auto& base : {executable.parent_path() / "assets", std::filesystem::path(DG_UI_ASSETS_DIR)}) {
        const auto path = base / "fonts" / file;
        sf::Font font;
        if (std::filesystem::exists(path) && font.openFromFile(path))
            return font;
    }
    throw std::runtime_error(std::string("font not found: ") + file);
}

} // namespace

std::filesystem::path executablePath(const char* argv0)
{
    std::error_code ec;
#ifdef __linux__
    auto path = std::filesystem::canonical("/proc/self/exe", ec);
    if (!ec)
        return path;
#endif
    auto fallback = std::filesystem::absolute(argv0, ec);
    return ec ? std::filesystem::path(argv0) : fallback;
}

Fonts::Fonts(const std::filesystem::path& executable)
    : title(loadFont(executable, "PirataOne-Regular.ttf"))
    , regular(loadFont(executable, "Almendra-Regular.ttf"))
    , bold(loadFont(executable, "Almendra-Bold.ttf"))
{
}

void drawText(sf::RenderTarget& target, const sf::Font& font, const sf::String& string, unsigned size, sf::Vector2f position, sf::Color color, Align align)
{
    sf::Text text(font, string, size);
    if (align == Align::Center) {
        const sf::FloatRect bounds = text.getLocalBounds();
        position.x -= bounds.position.x + bounds.size.x / 2.f;
    }
    position = {std::round(position.x), std::round(position.y)};
    text.setPosition(position + sf::Vector2f{1.f, 1.f});
    text.setFillColor(sf::Color(0, 0, 0, 200));
    target.draw(text);
    text.setPosition(position);
    text.setFillColor(color);
    target.draw(text);
}

void drawFrame(sf::RenderTarget& target, const sf::FloatRect& rect, sf::Color color)
{
    const auto outline = [&](float inset, sf::Color c) {
        sf::RectangleShape shape(rect.size - sf::Vector2f{inset, inset} * 2.f);
        shape.setPosition(rect.position + sf::Vector2f{inset, inset});
        shape.setFillColor(sf::Color::Transparent);
        shape.setOutlineColor(c);
        shape.setOutlineThickness(-1.f);
        target.draw(shape);
    };
    outline(0.f, color);
    outline(3.f, sf::Color(color.r, color.g, color.b, 90));
    const float radius = rect.size.y > 60.f ? 4.f : 2.5f;
    for (const float fx : {0.f, 1.f})
        for (const float fy : {0.f, 1.f}) {
            sf::CircleShape stud(radius, 4);
            stud.setOrigin({radius, radius});
            stud.setPosition(rect.position + sf::Vector2f{rect.size.x * fx, rect.size.y * fy});
            stud.setFillColor(color);
            target.draw(stud);
        }
}

void drawBox(sf::RenderTarget& target, const sf::FloatRect& rect)
{
    sf::RectangleShape back(rect.size);
    back.setPosition(rect.position);
    back.setFillColor(sf::Color(12, 9, 12, 235));
    target.draw(back);
    drawFrame(target, rect, theme::Bronze);
}

void drawOrnament(sf::RenderTarget& target, float cx, float y, float halfWidth, sf::Color color)
{
    const sf::Color clear(color.r, color.g, color.b, 0);
    for (const float side : {-1.f, 1.f}) {
        const sf::Vertex shape[] = {{{cx + side * 10.f, y - 1.5f}, color}, {{cx + side * 10.f, y + 1.5f}, color}, {{cx + side * halfWidth, y}, clear}};
        target.draw(shape, 3, sf::PrimitiveType::Triangles);
    }
    sf::CircleShape diamond(5.f, 4);
    diamond.setOrigin({5.f, 5.f});
    diamond.setPosition({cx, y});
    diamond.setFillColor(color);
    target.draw(diamond);
}

} // namespace dg
