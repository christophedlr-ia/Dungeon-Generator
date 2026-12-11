#include "app/Application.hpp"

#include "dg/map/MapFile.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace dg {

namespace {
constexpr float FadeTime = 0.35f;
constexpr float NoticeTime = 6.f;

// Away from the build directory, which is often wiped.
std::filesystem::path exportDirectory()
{
#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    return (home && *home ? std::filesystem::path(home) : std::filesystem::current_path()) / "Dungeon-Generator";
}
}

Application::Application(const std::filesystem::path& executable, const std::string& seedCode)
    : m_fonts(executable)
    , m_panel(m_fonts,
          {
              [this] {
                  Seed seed = m_wanted;
                  seed.text = Seed::randomText();
                  request(seed);
              },
              [this](const std::string& text) {
                  Seed seed = Seed::parse(text, m_wanted);
                  if (seed.text.empty())
                      seed.text = Seed::randomText();
                  request(seed);
              },
              [this](Algorithm algorithm) {
                  Seed seed = m_wanted;
                  seed.algorithm = algorithm;
                  request(seed);
              },
              [this](DungeonSize size) {
                  Seed seed = m_wanted;
                  seed.size = size;
                  request(seed);
              },
              [this] { m_panel.setNamesShown(m_names = !m_names); },
              [this] { recenter(); },
              [this] { exportMap(); },
          })
{
    createWindow();
    Seed seed = Seed::parse(seedCode, {});
    if (seed.text.empty())
        seed.text = Seed::randomText();
    request(seed);
}

void Application::createWindow()
{
    const sf::String title = utf8("Générateur de donjons");
    if (m_fullscreen) {
        m_window.create(sf::VideoMode::getDesktopMode(), title, sf::Style::Default, sf::State::Fullscreen);
    } else {
        m_window.create(sf::VideoMode({1440, 900}), title);
        m_window.setMinimumSize(sf::Vector2u{960, 818});
    }
    m_window.setFramerateLimit(60);
    const sf::Vector2f size(m_window.getSize());
    m_screenView = sf::View(sf::FloatRect({0.f, 0.f}, size));
    updateMapView();
}

void Application::run()
{
    sf::Clock clock;
    while (m_window.isOpen()) {
        while (const std::optional event = m_window.pollEvent())
            handle(*event);
        update(std::min(clock.restart().asSeconds(), 0.1f));
        draw();
    }
}

void Application::handle(const sf::Event& event)
{
    if (event.is<sf::Event::Closed>()) {
        m_window.close();
        return;
    }
    if (const auto* e = event.getIf<sf::Event::Resized>()) {
        const bool fitted = m_dungeon && std::abs(m_zoom - fitZoom()) < 0.001f;
        m_screenView = sf::View(sf::FloatRect({0.f, 0.f}, sf::Vector2f(e->size)));
        if (fitted)
            recenter();
        updateMapView();
        return;
    }
    if (const auto* e = event.getIf<sf::Event::MouseMoved>()) {
        if (m_dragging) {
            m_center -= sf::Vector2f(e->position - m_mouse) / m_zoom;
            updateMapView();
        }
        m_mouse = e->position;
    }
    if (event.is<sf::Event::MouseButtonReleased>() || event.is<sf::Event::FocusLost>())
        m_dragging = false;

    if (m_panel.handle(event))
        return;

    if (event.is<sf::Event::MouseButtonPressed>()) {
        m_dragging = true;
    } else if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        zoomAt(wheel->position, std::pow(1.18f, wheel->delta));
    } else if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        switch (key->code) {
        case sf::Keyboard::Key::N: {
            Seed seed = m_wanted;
            seed.text = Seed::randomText();
            request(seed);
            break;
        }
        case sf::Keyboard::Key::R: recenter(); break;
        case sf::Keyboard::Key::E: exportMap(); break;
        case sf::Keyboard::Key::F11:
            m_fullscreen = !m_fullscreen;
            createWindow();
            recenter();
            break;
        default: break;
        }
    }
}

void Application::exportMap()
{
    if (!m_dungeon)
        return;
    try {
        m_notice = utf8("Exporté : ") + sf::String(exportInto(*m_dungeon, exportDirectory()).wstring());
    } catch (const std::exception& e) {
        std::cerr << "Export failed: " << e.what() << '\n';
        m_notice = utf8("L'export a échoué dans ") + sf::String(exportDirectory().wstring());
    }
    m_noticeEnd = m_time + NoticeTime;
}

void Application::request(const Seed& seed)
{
    m_wanted = seed;
    m_pending = true;
}

void Application::update(float dt)
{
    m_time += dt;
    m_panel.update(dt);
    m_effects.update(dt);

    // The generation runs aside, so that the window never freezes.
    if (m_job.valid() && m_job.wait_for(std::chrono::seconds(0)) == std::future_status::ready && m_veil >= 1.f) {
        Result result = m_job.get();
        if (!m_pending) // otherwise a newer request makes this one obsolete
            adopt(std::move(result));
    }
    if (m_pending && !m_job.valid()) {
        m_pending = false;
        m_job = std::async(std::launch::async, [seed = m_wanted, limit = static_cast<int>(sf::Texture::getMaximumSize())] {
            Result result{generate(seed), {}};
            const int tile = std::clamp(limit / std::max(result.dungeon.width(), result.dungeon.height()), 8, 32);
            result.image = bake(result.dungeon, tile);
            return result;
        });
    }
    const bool busy = m_pending || m_job.valid();
    m_veil = std::clamp(m_veil + (busy ? dt : -dt) / FadeTime, 0.f, 1.f);
}

void Application::adopt(Result result)
{
    const sf::Vector2u size{static_cast<unsigned>(result.image.width), static_cast<unsigned>(result.image.height)};
    if (!m_texture.resize(size))
        return;
    m_texture.update(result.image.rgba.data());
    m_texture.setSmooth(true);
    (void)m_texture.generateMipmap(); // only a matter of quality when zoomed out
    m_tile = static_cast<float>(result.image.tile);
    m_dungeon = std::move(result.dungeon);
    m_panel.show(*m_dungeon);
    recenter();
}

sf::FloatRect Application::mapArea() const
{
    const sf::Vector2f size = m_screenView.getSize();
    return {{Panel::Width, 0.f}, {std::max(1.f, size.x - Panel::Width), size.y}};
}

float Application::fitZoom() const
{
    const sf::Vector2f image(m_texture.getSize()), area = mapArea().size;
    return image.x > 0.f ? std::min(area.x / image.x, area.y / image.y) : 1.f;
}

void Application::recenter()
{
    m_center = sf::Vector2f(m_texture.getSize()) / 2.f;
    m_zoom = fitZoom();
    updateMapView();
}

void Application::zoomAt(sf::Vector2i mouse, float factor)
{
    const float zoom = std::clamp(m_zoom * factor, fitZoom() * 0.7f, 2.5f);
    const sf::FloatRect area = mapArea();
    const sf::Vector2f offset = sf::Vector2f(mouse) - (area.position + area.size / 2.f);
    m_center += offset / m_zoom - offset / zoom; // the point under the cursor stays there
    m_zoom = zoom;
    updateMapView();
}

void Application::updateMapView()
{
    const sf::Vector2f size(m_texture.getSize());
    m_center.x = std::clamp(m_center.x, 0.f, size.x);
    m_center.y = std::clamp(m_center.y, 0.f, size.y);
    const sf::FloatRect area = mapArea();
    const sf::Vector2f window = m_screenView.getSize();
    m_mapView = sf::View(m_center, area.size / m_zoom);
    m_mapView.setViewport({{area.position.x / window.x, 0.f}, {area.size.x / window.x, 1.f}});
}

void Application::draw()
{
    m_window.clear(theme::Background);
    const sf::FloatRect area = mapArea();
    if (m_dungeon) {
        m_window.setView(m_mapView);
        m_window.draw(sf::Sprite(m_texture));
        m_effects.drawWorld(m_window, *m_dungeon, m_tile);
    }
    m_window.setView(m_screenView);
    m_effects.drawScreen(m_window, area);
    if (m_dungeon && m_veil <= 0.f) {
        if (m_names)
            drawLabels();
        drawTooltip();
    }
    if (m_veil > 0.f) {
        sf::RectangleShape veil(area.size);
        veil.setPosition(area.position);
        veil.setFillColor(sf::Color(5, 4, 8, static_cast<std::uint8_t>(m_veil * 255.f)));
        m_window.draw(veil);
        const auto alpha = static_cast<std::uint8_t>(m_veil * (170.f + 80.f * std::sin(m_time * 5.f)));
        drawText(m_window, m_fonts.title, utf8("Les ténèbres s'assemblent…"), 40, {area.position.x + area.size.x / 2.f, area.size.y / 2.f - 30.f},
            sf::Color(170, 50, 46, alpha), Align::Center);
    }
    drawNotice();
    m_panel.draw(m_window, m_screenView.getSize().y);
    m_window.display();
}

void Application::drawLabels()
{
    for (const Room& room : m_dungeon->rooms) {
        const sf::Vector2f world = sf::Vector2f{static_cast<float>(room.bounds.x) + static_cast<float>(room.bounds.w) / 2.f, static_cast<float>(room.bounds.y) + static_cast<float>(room.bounds.h) / 2.f} * m_tile;
        const sf::Vector2f p(m_window.mapCoordsToPixel(world, m_mapView));
        if (p.x < Panel::Width + 20.f)
            continue;
        const bool special = room.role == Role::Entrance || room.role == Role::Boss || room.role == Role::Treasure;
        const unsigned textSize = special ? 18 : 15;
        const float w = sf::Text(m_fonts.bold, utf8(label(room.role)), textSize).getLocalBounds().size.x + 14.f;
        sf::RectangleShape back({w, static_cast<float>(textSize) + 9.f});
        back.setPosition({p.x - w / 2.f, p.y - 13.f});
        back.setFillColor(sf::Color(8, 6, 9, 165));
        m_window.draw(back);
        drawText(m_window, m_fonts.bold, utf8(label(room.role)), textSize, p - sf::Vector2f{0.f, 12.f}, special ? theme::Gold : theme::Text, Align::Center);
    }
}

void Application::drawTooltip()
{
    if (m_dragging || !mapArea().contains(sf::Vector2f(m_mouse)))
        return;
    const sf::Vector2f world = m_window.mapPixelToCoords(m_mouse, m_mapView) / m_tile;
    const int x = static_cast<int>(std::floor(world.x)), y = static_cast<int>(std::floor(world.y));
    if (!m_dungeon->isFloor(x, y))
        return;

    sf::String title = utf8("Couloir"), detail;
    if (const int id = m_dungeon->roomAt(x, y); id >= 0) {
        const Room& room = m_dungeon->rooms[static_cast<std::size_t>(id)];
        title = utf8(label(room.role));
        detail = utf8(std::string("Forme : ") + label(room.shape) + " · " + std::to_string(room.bounds.w) + " × " + std::to_string(room.bounds.h));
    }
    sf::Text a(m_fonts.bold, title, 18), b(m_fonts.regular, detail, 15);
    const sf::Vector2f size{std::max(a.getLocalBounds().size.x, b.getLocalBounds().size.x) + 28.f, detail.isEmpty() ? 38.f : 60.f};
    const sf::Vector2f window = m_screenView.getSize();
    sf::Vector2f p = sf::Vector2f(m_mouse) + sf::Vector2f{18.f, 18.f};
    p.x = std::min(p.x, window.x - size.x - 8.f);
    p.y = std::min(p.y, window.y - size.y - 8.f);
    sf::RectangleShape back(size);
    back.setPosition(p);
    back.setFillColor(sf::Color(12, 9, 12, 235));
    m_window.draw(back);
    drawFrame(m_window, {p, size}, theme::Bronze);
    drawText(m_window, m_fonts.bold, title, 18, p + sf::Vector2f{14.f, 7.f}, theme::Gold);
    drawText(m_window, m_fonts.regular, detail, 15, p + sf::Vector2f{14.f, 32.f}, theme::Text);
}

void Application::drawNotice()
{
    if (m_time >= m_noticeEnd)
        return;
    const sf::FloatRect area = mapArea();
    const float w = sf::Text(m_fonts.regular, m_notice, 17).getLocalBounds().size.x + 36.f;
    const sf::FloatRect box({area.position.x + (area.size.x - w) / 2.f, area.size.y - 62.f}, {w, 40.f});
    sf::RectangleShape back(box.size);
    back.setPosition(box.position);
    back.setFillColor(sf::Color(12, 9, 12, 235));
    m_window.draw(back);
    drawFrame(m_window, box, theme::Bronze);
    drawText(m_window, m_fonts.regular, m_notice, 17, {box.position.x + w / 2.f, box.position.y + 8.f}, theme::Text, Align::Center);
}

} // namespace dg
