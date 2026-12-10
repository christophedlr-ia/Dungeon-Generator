#pragma once

#include "ui/Theme.hpp"

#include <string>

namespace dg {

// Single line of upper case ASCII.
class TextField {
public:
    explicit TextField(std::size_t maxLength) : m_max(maxLength) {}

    void setText(const std::string& text);
    const std::string& text() const { return m_text; }
    bool focused() const { return m_focused; }
    // Focusing selects everything, so that typing replaces the content.
    void focus();
    void blur() { m_focused = m_selected = false; }

    // Returns true when the event was used.
    bool handle(const sf::Event& event);
    void draw(sf::RenderTarget& target, const sf::Font& font, const sf::FloatRect& rect, float time) const;

private:
    std::string m_text;
    std::size_t m_max;
    std::size_t m_caret = 0;
    bool m_focused = false;
    bool m_selected = false; // the whole text

    void insert(char c);
    void eraseSelection();
};

} // namespace dg
