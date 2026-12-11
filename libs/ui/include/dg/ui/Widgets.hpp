#pragma once

#include "dg/ui/Theme.hpp"

#include <functional>
#include <string>

namespace dg {

struct Button {
    sf::FloatRect rect;
    std::string text;             // UTF-8
    std::function<void()> action;
    std::function<bool()> active; // drawn as selected
    bool primary = false;
    std::string badge = {};             // small mark on the right
    std::function<void()> alternate = {}; // right click
    std::function<bool()> enabled = {}; // dimmed otherwise
};
void drawButton(sf::RenderTarget& target, const Fonts& fonts, const Button& button, sf::Vector2f mouse);

// Title of a section, with a rule which goes as far as `right`.
void drawHeading(sf::RenderTarget& target, const Fonts& fonts, const std::string& text, sf::Vector2f position, float right);

// Box with a title and maybe a line of details, next to the mouse.
void drawTooltip(sf::RenderTarget& target, const Fonts& fonts, sf::Vector2f mouse, const std::string& title, const std::string& detail = {});

// Old stone, darker towards the edges.
sf::Texture stoneTexture();

} // namespace dg
