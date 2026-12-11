#include "dg/ui/MapWindow.hpp"

#include "dg/ui/SidePanel.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace dg {

namespace {
constexpr float FadeTime = 0.35f;
constexpr float NoticeTime = 6.f;
} // namespace

MapWindow::MapWindow(const std::filesystem::path& executable, std::string title) : m_title(std::move(title)), m_fonts(executable)
{
    createWindow();
}

void MapWindow::createWindow()
{
    if (m_fullscreen) {
        m_window.create(sf::VideoMode::getDesktopMode(), utf8(m_title), sf::Style::Default, sf::State::Fullscreen);
    } else {
        m_window.create(sf::VideoMode({1440, 900}), utf8(m_title));
        m_window.setMinimumSize(sf::Vector2u{960, 832});
    }
    m_window.setFramerateLimit(60);
    resize(m_window.getSize());
}

void MapWindow::resize(sf::Vector2u size)
{
    const sf::Vector2f window(size);
    m_screen = sf::View(sf::FloatRect({0.f, 0.f}, window));
    m_camera.setArea({{SidePanel::Width, 0.f}, {window.x - SidePanel::Width, window.y}}, window);
}

void MapWindow::run()
{
    sf::Clock clock;
    while (m_window.isOpen()) {
        while (const std::optional event = m_window.pollEvent())
            process(*event);
        const float dt = std::min(clock.restart().asSeconds(), 0.1f);
        m_time += dt;
        m_scene.update(dt);
        update(dt);
        m_veil = std::clamp(m_veil + (m_busy ? dt : -dt) / FadeTime, 0.f, 1.f);
        draw();
    }
}

void MapWindow::process(const sf::Event& event)
{
    if (event.is<sf::Event::Closed>()) {
        if (mayClose())
            m_window.close();
        return;
    }
    if (const auto* e = event.getIf<sf::Event::Resized>()) {
        resize(e->size);
        return;
    }
    if (const auto* e = event.getIf<sf::Event::MouseMoved>()) {
        if (m_dragging)
            m_camera.pan(sf::Vector2f(e->position - m_mouse));
        m_mouse = e->position;
    }
    if (event.is<sf::Event::MouseButtonReleased>() || event.is<sf::Event::FocusLost>())
        m_dragging = false;

    if (handle(event))
        return;

    if (event.is<sf::Event::MouseButtonPressed>()) {
        m_dragging = true;
    } else if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        m_camera.zoomAt(sf::Vector2f(wheel->position), std::pow(1.18f, wheel->delta));
    } else if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::R) {
            recenter();
        } else if (key->code == sf::Keyboard::Key::F11) {
            m_fullscreen = !m_fullscreen;
            createWindow();
            recenter();
        }
    }
}

void MapWindow::show(const Draft& draft)
{
    m_scene.show(draft);
    m_camera.setMap(m_scene.size());
}

void MapWindow::show(const Draft& draft, sf::Vector2f shift)
{
    const float before = m_scene.tile();
    m_scene.show(draft);
    m_camera.changeMap(m_scene.size(), m_scene.tile() / before, shift * m_scene.tile());
}

void MapWindow::notify(const std::string& text)
{
    m_notice = text;
    m_noticeEnd = m_time + NoticeTime;
}

void MapWindow::draw()
{
    m_window.clear(theme::Background);
    m_scene.draw(m_window, m_camera.view());
    m_window.setView(m_screen);
    m_scene.drawOverlay(m_window, m_camera.area());
    if (!m_scene.empty() && m_veil <= 0.f)
        drawOverMap(m_window);
    if (m_veil > 0.f)
        drawVeil();
    if (m_time < m_noticeEnd)
        drawNotice();
    drawPanel(m_window, m_screen.getSize().y);
    m_window.display();
}

void MapWindow::drawVeil()
{
    const sf::FloatRect area = m_camera.area();
    sf::RectangleShape veil(area.size);
    veil.setPosition(area.position);
    veil.setFillColor(sf::Color(5, 4, 8, static_cast<std::uint8_t>(m_veil * 255.f)));
    m_window.draw(veil);
    const auto alpha = static_cast<std::uint8_t>(m_veil * (170.f + 80.f * std::sin(m_time * 5.f)));
    drawText(m_window, m_fonts.title, utf8("Les ténèbres s'assemblent…"), 40, {area.position.x + area.size.x / 2.f, area.size.y / 2.f - 30.f},
        sf::Color(170, 50, 46, alpha), Align::Center);
}

void MapWindow::drawNotice()
{
    const sf::FloatRect area = m_camera.area();
    const float w = sf::Text(m_fonts.regular, utf8(m_notice), 17).getLocalBounds().size.x + 36.f;
    const sf::FloatRect box({area.position.x + (area.size.x - w) / 2.f, area.size.y - 62.f}, {w, 40.f});
    drawBox(m_window, box);
    drawText(m_window, m_fonts.regular, utf8(m_notice), 17, {box.position.x + w / 2.f, box.position.y + 8.f}, theme::Text, Align::Center);
}

} // namespace dg
