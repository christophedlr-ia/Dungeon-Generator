#include "dg/ui/Dialog.hpp"

#include <cmath>
#include <utility>

namespace dg {

Dialog::Dialog(const Fonts& fonts, std::string title, sf::Vector2f size)
    : Form(fonts), m_title(std::move(title)), m_area({0.f, 0.f}, size), m_stone(stoneTexture())
{
}

bool Dialog::handle(const sf::Event& event)
{
    if (!m_open)
        return false;
    if (handleWidgets(event, m_area))
        return true;
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::Escape)
            close();
        return key->code != sf::Keyboard::Key::F11;
    }
    return true;
}

void Dialog::draw(sf::RenderTarget& target)
{
    if (!m_open)
        return;
    const sf::View before = target.getView();
    const sf::Vector2f window = before.getSize(), middle = (window - m_area.size) / 2.f;
    m_area.position = {std::floor(middle.x), std::floor(middle.y)};

    sf::RectangleShape veil(window);
    veil.setFillColor(sf::Color(4, 3, 6, 170));
    target.draw(veil);
    sf::View inside = before;
    inside.setCenter(before.getCenter() - m_area.position);
    target.setView(inside);

    sf::RectangleShape back(m_area.size);
    back.setTexture(&m_stone);
    target.draw(back);
    drawFrame(target, {{7.f, 7.f}, m_area.size - sf::Vector2f{14.f, 14.f}}, theme::Bronze);
    drawText(target, m_fonts.title, utf8(m_title), 34, {m_area.size.x / 2.f, 16.f}, theme::Gold, Align::Center);
    drawOrnament(target, m_area.size.x / 2.f, 68.f, m_area.size.x / 2.f - 26.f, theme::Bronze);
    drawContent(target);
    drawWidgets(target);
    target.setView(before);
}

} // namespace dg
