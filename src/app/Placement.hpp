#pragma once

#include "dg/ui/Theme.hpp"
#include "ui/PortionDialog.hpp"

namespace dg {

// A portion which follows the mouse until it is set on the map.
class Placement {
public:
    explicit Placement(PortionDialog::Result result);

    const Dungeon& portion() const { return m_portion; }
    Point at() const { return m_at; }
    bool fits() const { return m_fits; }
    bool pinned() const { return m_pinned; }

    // `cell`: where the mouse is.
    void follow(const Map& map, sf::Vector2f cell);
    // Stays there, while the map is being drawn again.
    void pin() { m_pinned = true; }
    // `corner` and `cell`: its position and the size of a cell, on screen.
    void draw(sf::RenderTarget& target, sf::Vector2f corner, float cell, float time) const;

private:
    Dungeon m_portion;
    sf::Texture m_picture;
    Point m_at;
    bool m_placed = false, m_fits = true, m_pinned = false;
};

} // namespace dg
