#include "app/Application.hpp"

#include "dg/map/MapFile.hpp"
#include "dg/ui/Widgets.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <utility>

namespace dg {

namespace {

constexpr int LeastTile = 8, MostPixels = 32'000'000;
constexpr std::size_t MaxPast = 30;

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
              [this] { choose(Element::Portion); },
              [this] { choose(Element::Room); },
              [this] { choose(Element::Corridor); },
              [this] { requestBlank(); },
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
              [this] {
                  Seed seed = m_wanted;
                  if (seed.hybrid())
                      seed.parts.clear();
                  else
                      seed.setPart(seed.algorithm, seed.size);
                  request(seed);
              },
              [this](Algorithm algorithm) {
                  const Seed::Part* part = m_wanted.find(algorithm);
                  Seed seed = m_wanted;
                  if (!part)
                      seed.setPart(algorithm, DungeonSize::Small);
                  else if (part->size != DungeonSize::Large)
                      seed.setPart(algorithm, part->size == DungeonSize::Small ? DungeonSize::Medium : DungeonSize::Large);
                  else if (seed.parts.size() > 1)
                      seed.removePart(algorithm);
                  else
                      seed.setPart(algorithm, DungeonSize::Small); // one must remain
                  request(seed);
              },
              [this](Algorithm algorithm) {
                  Seed seed = m_wanted;
                  seed.removePart(algorithm);
                  if (seed.hybrid() && seed.parts != m_wanted.parts)
                      request(seed);
              },
              [this] { m_panel.setNamesShown(m_names = !m_names); },
              [this] { recenter(); },
              [this] { exportMap(); },
          })
    , m_portionDialog(fonts(), [this](ElementDialog::Result result) { m_placement.emplace(std::move(result)); })
    , m_roomDialog(fonts(), [this](ElementDialog::Result result) { m_placement.emplace(std::move(result)); })
    , m_corridorDialog(fonts(), [this](ElementDialog::Result result) { m_placement.emplace(std::move(result)); })
{
    Seed seed = Seed::parse(seedCode, {});
    if (seed.text.empty())
        seed.text = Seed::randomText();
    request(seed);
}

bool Application::handle(const sf::Event& event)
{
    if (ElementDialog* dialog = openDialog())
        return dialog->handle(event);
    if (m_panel.handle(event))
        return true;
    if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>(); press && m_placement && press->button == sf::Mouse::Button::Left) {
        // The mouse may have moved since the last frame.
        m_placement->follow(*m_dungeon, mouseCell());
        setElement();
        return true;
    }
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->code == sf::Keyboard::Key::Escape && m_placement && !m_placement->pinned()) {
            m_placement.reset();
            return true;
        }
        if (key->control && (key->code == sf::Keyboard::Key::Z || key->code == sf::Keyboard::Key::Y)) {
            key->code == sf::Keyboard::Key::Z && !key->shift ? undo() : redo();
            return true;
        }
        if (key->code == sf::Keyboard::Key::P) {
            choose(Element::Portion);
            return true;
        }
        if (key->code == sf::Keyboard::Key::S) {
            choose(Element::Room);
            return true;
        }
        if (key->code == sf::Keyboard::Key::C) {
            choose(Element::Corridor);
            return true;
        }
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
    if (m_dungeon->rooms.empty() && m_dungeon->additions == 0) {
        notify("La carte est vierge : rien à exporter");
        return;
    }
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
    if (m_wanted.hybrid())
        m_wanted.algorithm = m_wanted.parts.front().algorithm;
    m_panel.setWanted(m_wanted);
    renew([seed = m_wanted] { return generate(seed); });
}

void Application::requestBlank()
{
    renew([size = m_wanted.size] { return blankDungeon(size); });
}

void Application::renew(std::function<Dungeon()> make)
{
    m_placement.reset();
    m_nextIsNew = true;
    m_next = [this, make = std::move(make)] { start(Change::New, {}, make); };
}

void Application::requestRandom()
{
    Seed seed = m_wanted;
    seed.text = Seed::randomText();
    request(seed);
}

// --- Additions -------------------------------------------------------------------

void Application::choose(Element element)
{
    if (!m_dungeon || m_job.valid() || m_next)
        return;
    m_placement.reset();
    const auto none = [&](Role role) { return std::none_of(m_dungeon->rooms.begin(), m_dungeon->rooms.end(), [&](const Room& r) { return r.role == role; }); };
    const bool noEntrance = none(Role::Entrance), noThrone = none(Role::Boss);
    switch (element) {
    case Element::Portion: m_portionDialog.open(noEntrance, noThrone); break;
    case Element::Room: m_roomDialog.open(!noEntrance, !noThrone); break;
    case Element::Corridor: m_corridorDialog.open(); break;
    }
}

ElementDialog* Application::openDialog()
{
    for (ElementDialog* dialog : {static_cast<ElementDialog*>(&m_portionDialog), static_cast<ElementDialog*>(&m_roomDialog), static_cast<ElementDialog*>(&m_corridorDialog)})
        if (dialog->isOpen())
            return dialog;
    return nullptr;
}

void Application::setElement()
{
    if (m_job.valid() || m_next || m_placement->pinned())
        return;
    if (!m_placement->fits()) {
        notify(m_placement->mayTouch() ? "La place est déjà occupée" : "La portion chevauche ou touche le donjon");
        return;
    }
    const Point at = m_placement->at();
    const Rect bounds = extended(*m_dungeon, m_placement->element(), at);
    const int most = std::min(4096, static_cast<int>(sf::Texture::getMaximumSize()) / LeastTile);
    if (bounds.w > most || bounds.h > most || bounds.w > MostPixels / (LeastTile * LeastTile) / bounds.h) {
        notify("La carte serait trop grande");
        return;
    }
    m_placement->pin();
    start(Change::Place, Point{-bounds.x, -bounds.y}, [map = *m_dungeon, element = m_placement->element(), at] { return placePortion(map, element, at); });
}

void Application::undo()
{
    if (m_next && m_nextIsNew)
        return;
    m_placement.reset();
    m_nextIsNew = false;
    m_next = [this] {
        if (m_past.empty())
            return;
        const Step& step = m_past.back();
        std::optional<Point> shift;
        if (step.shift)
            shift = Point{-step.shift->x, -step.shift->y};
        start(Change::Undo, shift, [dungeon = step.dungeon] { return dungeon; });
    };
}

void Application::redo()
{
    if (m_next && m_nextIsNew)
        return;
    m_placement.reset();
    m_nextIsNew = false;
    m_next = [this] {
        if (!m_future.empty())
            start(Change::Redo, m_future.back().shift, [dungeon = m_future.back().dungeon] { return dungeon; });
    };
}

// --- Changes of the map ----------------------------------------------------------

void Application::start(Change change, std::optional<Point> shift, std::function<Dungeon()> make)
{
    m_change = change;
    m_shift = shift;
    m_job = std::async(std::launch::async, [make = std::move(make), limit = static_cast<int>(sf::Texture::getMaximumSize())] {
        Dungeon dungeon = make();
        // Hybrids may be huge: their cells get smaller rather than fill up
        // the memory of the graphics card.
        int tile = std::clamp(limit / std::max(dungeon.width(), dungeon.height()), LeastTile, 32);
        while (tile > LeastTile && tile * dungeon.width() * tile * dungeon.height() > MostPixels)
            --tile;
        Draft draft = prepare(dungeon, dungeon.props, dungeon.lights, tile);
        return Result{std::move(dungeon), std::move(draft)};
    });
}

void Application::finish(Result result)
{
    switch (m_change) {
    case Change::New:
        // What was made by hand is not lost.
        if (m_dungeon && m_dungeon->additions > 0)
            m_past.push_back({std::move(*m_dungeon), {}});
        m_future.clear();
        break;
    case Change::Place:
        m_past.push_back({std::move(*m_dungeon), m_shift});
        m_future.clear();
        m_placement.reset();
        notify("Placement effectué · Ctrl+Z pour annuler");
        break;
    case Change::Undo: {
        const std::optional<Point> shift = m_past.back().shift;
        m_past.pop_back();
        m_future.push_back({std::move(*m_dungeon), shift});
        notify("Annulé · Ctrl+Y pour rétablir");
        break;
    }
    case Change::Redo: {
        const std::optional<Point> shift = m_future.back().shift;
        m_future.pop_back();
        m_past.push_back({std::move(*m_dungeon), shift});
        notify("Rétabli · Ctrl+Z pour annuler");
        break;
    }
    }
    if (m_past.size() > MaxPast)
        m_past.erase(m_past.begin());

    if (m_shift)
        show(result.draft, {static_cast<float>(m_shift->x), static_cast<float>(m_shift->y)});
    else
        show(result.draft);
    m_dungeon = std::move(result.dungeon);
    m_panel.show(*m_dungeon);
}

void Application::update(float dt)
{
    m_panel.update(dt);
    m_portionDialog.update(dt);
    m_roomDialog.update(dt);
    m_corridorDialog.update(dt);

    // The generation runs aside, so that the window never freezes.
    if (m_job.valid() && m_job.wait_for(std::chrono::seconds(0)) == std::future_status::ready && (m_change != Change::New || veiled())) {
        Result result = m_job.get();
        // A newer request makes another whole map obsolete.
        if (m_change != Change::New || !m_next || !m_nextIsNew)
            finish(std::move(result));
    }
    if (m_next && !m_job.valid())
        std::exchange(m_next, nullptr)();
    setBusy((m_job.valid() && m_change == Change::New) || (m_next && m_nextIsNew));

    if (m_placement && mouseOnMap())
        m_placement->follow(*m_dungeon, mouseCell());
}

void Application::drawOverMap(sf::RenderTarget& target)
{
    if (m_names)
        drawLabels(target);
    if (m_placement)
        drawPlacement(target);
    else if (!openDialog())
        drawRoomTooltip(target);
}

void Application::drawPanel(sf::RenderTarget& target, float height)
{
    m_panel.draw(target, height);
    if (ElementDialog* dialog = openDialog())
        dialog->draw(target);
}

void Application::drawPlacement(sf::RenderTarget& target)
{
    const Point at = m_placement->at();
    const sf::Vector2f corner = onScreen({static_cast<float>(at.x), static_cast<float>(at.y)});
    m_placement->draw(target, corner, onScreen({static_cast<float>(at.x + 1), static_cast<float>(at.y)}).x - corner.x, time());
    if (!mouseOnMap() || m_placement->pinned())
        return;
    if (m_placement->fits())
        drawTooltip(target, fonts(), mouse(), "Clic gauche : placer", "Échap : annuler · clic droit : déplacer la carte");
    else if (m_placement->mayTouch())
        drawTooltip(target, fonts(), mouse(), "Place occupée", "Deux salles doivent garder un mur entre elles");
    else
        drawTooltip(target, fonts(), mouse(), "Trop près du donjon", "Laissez au moins un mur entre les deux");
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
