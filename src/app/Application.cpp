#include "app/Application.hpp"

#include "dg/map/MapFile.hpp"
#include "dg/ui/Widgets.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace dg {

namespace {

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

std::string toUtf8(const std::filesystem::path& path)
{
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

} // namespace

Application::Application(const std::filesystem::path& executable, const std::string& seedCode)
    : MapWindow(executable, "Générateur de donjons")
    , m_panel(fonts(),
          {
              [this] { requestRandom(); },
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
    Seed seed = Seed::parse(seedCode, {});
    if (seed.text.empty())
        seed.text = Seed::randomText();
    request(seed);
}

bool Application::handle(const sf::Event& event)
{
    if (m_panel.handle(event))
        return true;
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::N) {
            requestRandom();
            return true;
        }
        if (key->code == sf::Keyboard::Key::E) {
            exportMap();
            return true;
        }
    }
    return false;
}

void Application::exportMap()
{
    if (!m_dungeon)
        return;
    try {
        notify("Exporté : " + toUtf8(exportInto(*m_dungeon, exportDirectory())));
    } catch (const std::exception& e) {
        std::cerr << "Export failed: " << e.what() << '\n';
        notify("L'export a échoué dans " + toUtf8(exportDirectory()));
    }
}

void Application::request(const Seed& seed)
{
    m_wanted = seed;
    m_pending = true;
}

void Application::requestRandom()
{
    Seed seed = m_wanted;
    seed.text = Seed::randomText();
    request(seed);
}

void Application::update(float dt)
{
    m_panel.update(dt);

    // The generation runs aside, so that the window never freezes.
    if (m_job.valid() && m_job.wait_for(std::chrono::seconds(0)) == std::future_status::ready && veiled()) {
        Result result = m_job.get();
        if (!m_pending) { // otherwise a newer request makes this one obsolete
            show(result.draft);
            m_dungeon = std::move(result.dungeon);
            m_panel.show(*m_dungeon);
        }
    }
    if (m_pending && !m_job.valid()) {
        m_pending = false;
        m_job = std::async(std::launch::async, [seed = m_wanted, limit = static_cast<int>(sf::Texture::getMaximumSize())] {
            Dungeon dungeon = generate(seed);
            const int tile = std::clamp(limit / std::max(dungeon.width(), dungeon.height()), 8, 32);
            Draft draft = prepare(dungeon, dungeon.props, dungeon.lights, tile);
            return Result{std::move(dungeon), std::move(draft)};
        });
    }
    setBusy(m_pending || m_job.valid());
}

void Application::drawOverMap(sf::RenderTarget& target)
{
    if (m_names)
        drawLabels(target);
    drawRoomTooltip(target);
}

void Application::drawLabels(sf::RenderTarget& target)
{
    for (const Room& room : m_dungeon->rooms) {
        const sf::Vector2f p = onScreen({static_cast<float>(room.bounds.x) + static_cast<float>(room.bounds.w) / 2.f, static_cast<float>(room.bounds.y) + static_cast<float>(room.bounds.h) / 2.f});
        if (p.x < Panel::Width + 20.f)
            continue;
        const bool special = room.role == Role::Entrance || room.role == Role::Boss || room.role == Role::Treasure;
        const unsigned textSize = special ? 18 : 15;
        const float w = sf::Text(fonts().bold, utf8(label(room.role)), textSize).getLocalBounds().size.x + 14.f;
        sf::RectangleShape back({w, static_cast<float>(textSize) + 9.f});
        back.setPosition({p.x - w / 2.f, p.y - 13.f});
        back.setFillColor(sf::Color(8, 6, 9, 165));
        target.draw(back);
        drawText(target, fonts().bold, utf8(label(room.role)), textSize, p - sf::Vector2f{0.f, 12.f}, special ? theme::Gold : theme::Text, Align::Center);
    }
}

void Application::drawRoomTooltip(sf::RenderTarget& target)
{
    if (!mouseOnMap())
        return;
    const sf::Vector2f cell = mouseCell();
    const int x = static_cast<int>(std::floor(cell.x)), y = static_cast<int>(std::floor(cell.y));
    if (!m_dungeon->isFloor(x, y))
        return;
    if (const int id = m_dungeon->roomAt(x, y); id >= 0) {
        const Room& room = m_dungeon->rooms[static_cast<std::size_t>(id)];
        drawTooltip(target, fonts(), mouse(), label(room.role),
            std::string("Forme : ") + label(room.shape) + " · " + std::to_string(room.bounds.w) + " × " + std::to_string(room.bounds.h));
    } else {
        drawTooltip(target, fonts(), mouse(), "Couloir");
    }
}

} // namespace dg
