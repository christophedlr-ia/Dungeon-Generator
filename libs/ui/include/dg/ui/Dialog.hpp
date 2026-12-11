#pragma once

#include "dg/ui/Form.hpp"

#include <string>

namespace dg {

// Box in the middle of the window. As long as it is open, everything else waits.
class Dialog : public Form {
public:
    Dialog(const Fonts& fonts, std::string title, sf::Vector2f size);

    bool isOpen() const { return m_open; }
    void close() { m_open = false; }

    // Returns true when the event was used, which is nearly always: F11 only
    // is left to the window.
    virtual bool handle(const sf::Event& event);
    // Over the whole window, when it is open.
    void draw(sf::RenderTarget& target);

protected:
    sf::Vector2f size() const { return m_area.size; }
    sf::FloatRect area() const { return m_area; } // in pixels of the window
    void open() { m_open = true; }

    // Everything but the title, the buttons and the fields; from the corner of
    // the box.
    virtual void drawContent(sf::RenderTarget& target) = 0;

private:
    std::string m_title;
    sf::FloatRect m_area;
    sf::Texture m_stone;
    bool m_open = false;
};

} // namespace dg
