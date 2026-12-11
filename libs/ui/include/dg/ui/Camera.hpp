#pragma once

#include <SFML/Graphics.hpp>

namespace dg {

// What part of the map the window shows. Positions on screen are in pixels of
// the window, those on the map in pixels of the map.
class Camera {
public:
    // `area` is where the map lies in the window. Keeps showing the whole map
    // if it did.
    void setArea(const sf::FloatRect& area, sf::Vector2f window);
    // Another map: shows it whole.
    void setMap(sf::Vector2f size);
    // The same map, after it has grown or shrunk: its former pixels are now
    // `scale` times as large, and its corner lies at `offset`. What is on screen
    // stays there, unless the whole map did: it still does.
    void changeMap(sf::Vector2f size, float scale, sf::Vector2f offset);

    void recenter();
    void pan(sf::Vector2f pixels);
    // The point under the mouse stays there.
    void zoomAt(sf::Vector2f mouse, float factor);

    const sf::FloatRect& area() const { return m_area; }
    const sf::View& view() const { return m_view; }
    float zoom() const { return m_zoom; } // screen pixels per map pixel
    sf::Vector2f toMap(sf::Vector2f screen) const { return m_center + (screen - middle()) / m_zoom; }
    sf::Vector2f toScreen(sf::Vector2f map) const { return middle() + (map - m_center) * m_zoom; }

private:
    sf::FloatRect m_area{{0.f, 0.f}, {1.f, 1.f}};
    sf::Vector2f m_window{1.f, 1.f}, m_map, m_center;
    float m_zoom = 1.f;
    sf::View m_view;

    sf::Vector2f middle() const { return m_area.position + m_area.size / 2.f; }
    float fitZoom() const;
    void update();
};

} // namespace dg
