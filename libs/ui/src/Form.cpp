#include "dg/ui/Form.hpp"

namespace dg {

bool Form::handleWidgets(const sf::Event& event, const sf::FloatRect& area)
{
    if (const auto* e = event.getIf<sf::Event::MouseMoved>()) {
        m_mouse = sf::Vector2f(e->position) - area.position;
        return false;
    }
    if (const auto* e = event.getIf<sf::Event::MouseButtonPressed>()) {
        m_mouse = sf::Vector2f(e->position) - area.position;
        const bool inside = area.contains(sf::Vector2f(e->position));
        const bool right = e->button == sf::Mouse::Button::Right;
        if (inside && !right && e->button != sf::Mouse::Button::Left)
            return true;
        const Button* pressed = nullptr;
        for (const Button& b : m_buttons)
            if (inside && b.rect.contains(m_mouse) && (!b.enabled || b.enabled()))
                pressed = &b;
        if (inside && right) {
            if (pressed && pressed->alternate)
                pressed->alternate();
            return true;
        }
        // The buttons may need what is being typed.
        if (!pressed)
            for (Field& f : m_fields) {
                if (!inside || !f.rect.contains(m_mouse) || (f.enabled && !f.enabled()))
                    f.input.blur();
                else if (!f.input.focused())
                    f.input.focus();
            }
        if (pressed)
            pressed->action();
        return inside;
    }
    if (const auto* e = event.getIf<sf::Event::MouseWheelScrolled>())
        return area.contains(sf::Vector2f(e->position));
    for (Field& f : m_fields) {
        if (!f.input.focused() || (f.enabled && !f.enabled()))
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

void Form::drawWidgets(sf::RenderTarget& target) const
{
    for (const Field& f : m_fields)
        if (!f.enabled || f.enabled())
            f.input.draw(target, m_fonts.bold, f.rect, m_time);
    for (const Button& b : m_buttons)
        drawButton(target, m_fonts, b, m_mouse);
}

} // namespace dg
