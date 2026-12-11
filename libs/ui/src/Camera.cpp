#include "dg/ui/Camera.hpp"

#include <algorithm>
#include <cmath>

namespace dg {

void Camera::setArea(const sf::FloatRect& area, sf::Vector2f window)
{
    const bool fitted = std::abs(m_zoom - fitZoom()) < 0.001f;
    m_area = {area.position, {std::max(1.f, area.size.x), std::max(1.f, area.size.y)}};
    m_window = {std::max(1.f, window.x), std::max(1.f, window.y)};
    if (fitted)
        recenter();
    else
        update();
}

void Camera::setMap(sf::Vector2f size)
{
    m_map = size;
    recenter();
}

void Camera::changeMap(sf::Vector2f size, float scale, sf::Vector2f offset)
{
    const bool fitted = std::abs(m_zoom - fitZoom()) < 0.001f;
    m_map = size;
    if (fitted) {
        recenter();
        return;
    }
    m_center = m_center * scale + offset;
    m_zoom /= scale;
    update();
}

void Camera::recenter()
{
    m_center = m_map / 2.f;
    m_zoom = fitZoom();
    update();
}

void Camera::pan(sf::Vector2f pixels)
{
    m_center -= pixels / m_zoom;
    update();
}

void Camera::zoomAt(sf::Vector2f mouse, float factor)
{
    const float least = fitZoom() * 0.7f;
    const float zoom = std::clamp(m_zoom * factor, least, std::max(2.5f, least));
    const sf::Vector2f offset = mouse - middle();
    m_center += offset / m_zoom - offset / zoom;
    m_zoom = zoom;
    update();
}

float Camera::fitZoom() const
{
    return m_map.x > 0.f && m_map.y > 0.f ? std::min(m_area.size.x / m_map.x, m_area.size.y / m_map.y) : 1.f;
}

void Camera::update()
{
    m_center.x = std::clamp(m_center.x, 0.f, m_map.x);
    m_center.y = std::clamp(m_center.y, 0.f, m_map.y);
    m_view = sf::View(m_center, m_area.size / m_zoom);
    m_view.setViewport({m_area.position.componentWiseDiv(m_window), m_area.size.componentWiseDiv(m_window)});
}

} // namespace dg
