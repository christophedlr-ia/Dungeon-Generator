#include "dg/ui/SidePanel.hpp"

#include <utility>

namespace dg {

SidePanel::SidePanel(const Fonts& fonts, std::string title) : m_fonts(fonts), m_title(std::move(title)), m_stone(stoneTexture()) {}

bool SidePanel::handle(const sf::Event& event)
{
    if (const auto* e = event.getIf<sf::Event::MouseMoved>()) {
        m_mouse = sf::Vector2f(e->position);
        return false;
    }
    if (const auto* e = event.getIf<sf::Event::MouseButtonPressed>()) {
        m_mouse = sf::Vector2f(e->position);
        const bool inside = m_mouse.x < Width;
        const bool right = e->button == sf::Mouse::Button::Right;
        if (inside && !right && e->button != sf::Mouse::Button::Left)
            return true;
        const Button* pressed = nullptr;
        for (const Button& b : m_buttons)
            if (inside && b.rect.contains(m_mouse))
                pressed = &b;
        if (inside && right) {
            if (pressed && pressed->alternate)
                pressed->alternate();
            return true;
        }
        // The buttons may need what is being typed.
        if (!pressed)
            for (Field& f : m_fields) {
                if (!inside || !f.rect.contains(m_mouse))
                    f.input.blur();
                else if (!f.input.focused())
                    f.input.focus();
            }
        if (pressed)
            pressed->action();
        return inside;
    }
    if (const auto* e = event.getIf<sf::Event::MouseWheelScrolled>())
        return static_cast<float>(e->position.x) < Width;
    for (Field& f : m_fields) {
        if (!f.input.focused())
            continue;
        if (const auto* e = event.getIf<sf::Event::KeyPressed>()) {
            if (e->code == sf::Keyboard::Key::Enter) {
                if (f.submit)
                    f.submit();
                return true;
            }
            if (e->code == sf::Keyboard::Key::Escape) {
                if (f.original)
                    f.input.setText(f.original());
                f.input.blur();
                return true;
            }
        }
        return f.input.handle(event);
    }
    return false;
}

void SidePanel::draw(sf::RenderTarget& target, float height) const
{
    sf::RectangleShape back({Width, height});
    back.setTexture(&m_stone);
    target.draw(back);
    drawFrame(target, {{7.f, 7.f}, {Width - 14.f, height - 14.f}}, theme::Bronze);
    drawText(target, m_fonts.title, utf8(m_title), 34, {Width / 2.f, 22.f}, theme::Gold, Align::Center);
    drawOrnament(target, Width / 2.f, 78.f, Inner / 2.f, theme::Bronze);
    drawContent(target, height);
    for (const Field& f : m_fields)
        f.input.draw(target, m_fonts.bold, f.rect, m_time);
    for (const Button& b : m_buttons)
        drawButton(target, m_fonts, b, m_mouse);
}

void SidePanel::drawLine(sf::RenderTarget& target, float y, const std::string& name, const std::string& value) const
{
    drawText(target, m_fonts.regular, utf8(name), 17, {Left, y}, theme::Muted);
    const sf::Text text(m_fonts.bold, utf8(value), 17);
    drawText(target, m_fonts.bold, utf8(value), 17, {Width - Left - text.getLocalBounds().size.x - 2.f, y}, theme::Text);
}

} // namespace dg
