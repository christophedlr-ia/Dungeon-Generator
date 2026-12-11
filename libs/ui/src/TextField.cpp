#include "dg/ui/TextField.hpp"

#include <algorithm>
#include <cmath>

namespace dg {

void TextField::setText(const std::string& text)
{
    m_text = utf8(text).substring(0, m_max);
    m_caret = m_text.getSize();
    m_selected = false;
}

std::string TextField::text() const
{
    const sf::U8String text = m_text.toUtf8();
    return {text.begin(), text.end()};
}

void TextField::focus()
{
    m_focused = true;
    m_selected = !m_text.isEmpty();
    m_caret = m_text.getSize();
}

void TextField::eraseSelection()
{
    if (m_selected)
        setText("");
}

void TextField::insert(char32_t c)
{
    // Control characters.
    if (c < U' ' || (c >= 0x7f && c < 0xa0))
        return;
    if (m_accepts == Accepts::Digits && (c < U'0' || c > U'9'))
        return;
    if (m_accepts == Accepts::UpperAscii) {
        if (c > U'~')
            return;
        if (c >= U'a' && c <= U'z')
            c = c - U'a' + U'A';
    }
    eraseSelection();
    if (m_text.getSize() < m_max) {
        m_text.insert(m_caret, sf::String(c));
        ++m_caret;
    }
}

bool TextField::handle(const sf::Event& event)
{
    if (!m_focused)
        return false;
    if (const auto* e = event.getIf<sf::Event::TextEntered>()) {
        // Skip what Ctrl shortcuts produce; AltGr characters come with both.
        const bool control = sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LControl) || sf::Keyboard::isKeyPressed(sf::Keyboard::Key::RControl);
        if (!control)
            insert(e->unicode);
        return true;
    }
    const auto* key = event.getIf<sf::Event::KeyPressed>();
    if (!key)
        return false;
    using Key = sf::Keyboard::Key;
    if (key->control) {
        if (key->code == Key::A)
            m_selected = !m_text.isEmpty();
        else if (key->code == Key::C)
            sf::Clipboard::setString(m_text);
        else if (key->code == Key::V) {
            eraseSelection();
            for (const char32_t c : sf::Clipboard::getString())
                insert(c);
        }
        return true;
    }
    switch (key->code) {
    case Key::Backspace:
        if (m_selected)
            eraseSelection();
        else if (m_caret > 0)
            m_text.erase(--m_caret, 1);
        break;
    case Key::Delete:
        if (m_selected)
            eraseSelection();
        else if (m_caret < m_text.getSize())
            m_text.erase(m_caret, 1);
        break;
    case Key::Left: m_caret = m_selected ? 0 : m_caret - (m_caret > 0); m_selected = false; break;
    case Key::Right: m_caret = m_selected ? m_text.getSize() : std::min(m_caret + 1, m_text.getSize()); m_selected = false; break;
    case Key::Home: m_caret = 0; m_selected = false; break;
    case Key::End: m_caret = m_text.getSize(); m_selected = false; break;
    default: break;
    }
    return true; // typing must not trigger the shortcuts
}

void TextField::draw(sf::RenderTarget& target, const sf::Font& font, const sf::FloatRect& rect, float time) const
{
    sf::RectangleShape back(rect.size);
    back.setPosition(rect.position);
    back.setFillColor(sf::Color(8, 6, 8));
    back.setOutlineThickness(-1.f);
    back.setOutlineColor(m_focused ? theme::Gold : theme::Bronze);
    target.draw(back);

    // Shrink long texts rather than scrolling them.
    const float room = rect.size.x - 24.f;
    sf::Text text(font, m_text, 22);
    while (text.getCharacterSize() > 8 && text.getLocalBounds().size.x > room)
        text.setCharacterSize(text.getCharacterSize() - 1);
    const sf::Vector2f origin{rect.position.x + 12.f, std::round(rect.position.y + (rect.size.y - static_cast<float>(text.getCharacterSize()) * 1.3f) / 2.f)};
    text.setPosition(origin);

    if (m_selected) {
        sf::RectangleShape mark({text.getLocalBounds().size.x + 4.f, rect.size.y - 14.f});
        mark.setPosition({origin.x - 2.f, rect.position.y + 7.f});
        mark.setFillColor(theme::Blood);
        target.draw(mark);
    }
    text.setFillColor(theme::Text);
    target.draw(text);
    if (m_focused && !m_selected && std::fmod(time, 1.f) < 0.55f) {
        sf::RectangleShape caret({1.5f, rect.size.y - 16.f});
        const sf::FloatRect before = sf::Text(font, m_text.substring(0, m_caret), text.getCharacterSize()).getLocalBounds();
        caret.setPosition({origin.x + before.position.x + before.size.x + 2.f, rect.position.y + 8.f});
        caret.setFillColor(theme::Gold);
        target.draw(caret);
    }
}

} // namespace dg
