#pragma once

#include <SFML/Graphics.hpp>

#include <filesystem>
#include <string>

namespace dg {

namespace theme {
constexpr sf::Color Background{7, 6, 10};
constexpr sf::Color Text{205, 192, 168};
constexpr sf::Color Muted{178, 165, 145};
constexpr sf::Color Gold{214, 170, 92};
constexpr sf::Color Bronze{112, 84, 48};
constexpr sf::Color Blood{122, 22, 26};
} // namespace theme

// Of the running program.
std::filesystem::path executablePath(const char* argv0);

struct Fonts {
    sf::Font title, regular, bold;

    // Looks for the assets next to the executable, then in the sources.
    explicit Fonts(const std::filesystem::path& executable);
};

inline sf::String utf8(const std::string& text)
{
    return sf::String::fromUtf8(text.begin(), text.end());
}

enum class Align { Left, Center };

// Draws a line of text whose top left (or top centre) is at the position.
void drawText(sf::RenderTarget& target, const sf::Font& font, const sf::String& text, unsigned size, sf::Vector2f position, sf::Color color, Align align = Align::Left);

// Bronze double frame with corner studs.
void drawFrame(sf::RenderTarget& target, const sf::FloatRect& rect, sf::Color color);

// Dark box within such a frame.
void drawBox(sf::RenderTarget& target, const sf::FloatRect& rect);

// Tapered rule with a central diamond.
void drawOrnament(sf::RenderTarget& target, float centerX, float y, float halfWidth, sf::Color color);

} // namespace dg
