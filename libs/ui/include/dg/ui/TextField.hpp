#pragma once

#include "dg/ui/Theme.hpp"

#include <string>

namespace dg {

// Single line of text.
class TextField {
public:
    enum class Accepts {
        Anything,
        UpperAscii, // lower case letters are turned into upper case
        Digits,
    };

    explicit TextField(std::size_t maxLength, Accepts accepts = Accepts::Anything) : m_max(maxLength), m_accepts(accepts) {}

    // UTF-8.
    void setText(const std::string& text);
    std::string text() const;
    // As if it was typed.
    void insert(char32_t c);
    bool focused() const { return m_focused; }
    // Focusing selects everything, so that typing replaces the content.
    void focus();
    void blur() { m_focused = m_selected = false; }

    // Returns true when the event was used.
    bool handle(const sf::Event& event);
    void draw(sf::RenderTarget& target, const sf::Font& font, const sf::FloatRect& rect, float time) const;

private:
    sf::String m_text;
    std::size_t m_max;
    Accepts m_accepts;
    std::size_t m_caret = 0;
    bool m_focused = false;
    bool m_selected = false; // the whole text

    void eraseSelection();
};

} // namespace dg
