#pragma once

#include "dg/ui/Theme.hpp"
#include "gen/Portion.hpp"
#include "ui/ElementDialog.hpp"

namespace dg {

// Something which follows the mouse until it is set on the map.
class Placement {
public:
    explicit Placement(ElementDialog::Result result);

    const Dungeon& element() const { return m_element; }
    Point at() const { return m_at; }
    bool fits() const { return m_fits; }
    bool mayTouch() const { return m_mayTouch; }
    bool pinned() const { return m_pinned; }

    // `cell`: where the mouse is.
    void follow(const Map& map, sf::Vector2f cell);
    // Stays there, while the map is being drawn again.
    void pin() { m_pinned = true; }
    // `corner` and `cell`: its position and the size of a cell, on screen.
    void draw(sf::RenderTarget& target, sf::Vector2f corner, float cell, float time) const;

private:
    Dungeon m_element;
    sf::Texture m_picture;
    Point m_at;
    bool m_mayTouch;
    bool m_placed = false, m_fits = true, m_pinned = false;
};

} // namespace dg
