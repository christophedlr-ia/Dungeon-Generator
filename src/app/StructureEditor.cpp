#include "app/StructureEditor.hpp"

#include "dg/ui/Widgets.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <utility>

namespace dg {

namespace {

using Mode = StructureEditor::Mode;

constexpr int WidestDoor = 8;

const char* label(Mode mode)
{
    static const char* const names[] = {"Naviguer", "Sols", "Murs", "Portes", "Nature", "Sélection"};
    return names[static_cast<int>(mode)];
}

// The tools of each mode, in the order of the bar.
std::vector<Tool> toolsOf(Mode mode)
{
    switch (mode) {
    case Mode::Floors: return {Tool::RoomFloor, Tool::CorridorFloor, Tool::EraseFloor};
    case Mode::Walls: return {Tool::AddWall, Tool::RemoveWall, Tool::Opening};
    case Mode::Doors: return {Tool::WoodDoor, Tool::IronDoor, Tool::RemoveDoor};
    case Mode::Nature: return {Tool::Flood, Tool::Dry, Tool::Cut, Tool::Rounded, Tool::Natural};
    default: return {};
    }
}

Point cellAt(sf::Vector2f cell)
{
    return {static_cast<int>(std::floor(cell.x)), static_cast<int>(std::floor(cell.y))};
}

Rect between(Point a, Point b)
{
    const int x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::abs(a.x - b.x) + 1, std::abs(a.y - b.y) + 1};
}

bool contains(const Rect& r, Point p)
{
    return p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h;
}

// What each tool shows before it acts.
sf::Color previewColor(Tool tool)
{
    switch (tool) {
    case Tool::RoomFloor:
    case Tool::CorridorFloor:
    case Tool::RemoveWall:
    case Tool::Opening: return {240, 200, 110, 130};
    case Tool::EraseFloor:
    case Tool::AddWall:
    case Tool::RemoveDoor: return {200, 52, 40, 150};
    case Tool::Flood: return {70, 150, 215, 150};
    case Tool::Dry: return {190, 150, 90, 130};
    case Tool::WoodDoor: return {160, 104, 52, 190};
    case Tool::IronDoor: return {160, 160, 172, 190};
    default: return {170, 120, 215, 130};
    }
}

class Painter {
public:
    explicit Painter(const std::function<sf::Vector2f(sf::Vector2f)>& toScreen) : m_toScreen(toScreen) {}

    void fill(const Rect& r, sf::Color color)
    {
        const sf::Vector2f a = corner(r.x, r.y), b = corner(r.x + r.w, r.y + r.h);
        quad(a, b, color);
    }

    void outline(const Rect& r, sf::Color color, float thickness)
    {
        const sf::Vector2f a = corner(r.x, r.y), b = corner(r.x + r.w, r.y + r.h);
        quad(a, {b.x, a.y + thickness}, color);
        quad({a.x, b.y - thickness}, b, color);
        quad(a, {a.x + thickness, b.y}, color);
        quad({b.x - thickness, a.y}, b, color);
    }

    void draw(sf::RenderTarget& target) const { target.draw(m_quads); }

private:
    const std::function<sf::Vector2f(sf::Vector2f)>& m_toScreen;
    sf::VertexArray m_quads{sf::PrimitiveType::Triangles};

    sf::Vector2f corner(int x, int y) const { return m_toScreen({static_cast<float>(x), static_cast<float>(y)}); }

    void quad(sf::Vector2f a, sf::Vector2f b, sf::Color color)
    {
        for (const sf::Vector2f p : {a, sf::Vector2f{b.x, a.y}, b, a, b, sf::Vector2f{a.x, b.y}})
            m_quads.append({p, color});
    }
};

} // namespace

StructureEditor::StructureEditor(const Fonts& fonts, Host host) : m_fonts(fonts), m_host(std::move(host)), m_bar(fonts)
{
    for (int m = 0; m < ModeCount; ++m)
        if (const std::vector<Tool> tools = toolsOf(static_cast<Mode>(m)); !tools.empty())
            m_tools[static_cast<std::size_t>(m)] = tools.front();
    rebuild();
}

// --- State -----------------------------------------------------------------------

void StructureEditor::setMode(Mode mode)
{
    m_mode = mode;
    m_trace.clear();
    m_selecting = false;
    if (mode != Mode::Select)
        m_selection.reset();
    if (mode != Mode::Doors)
        m_door.reset();
    rebuild();
}

void StructureEditor::setTool(Tool tool)
{
    m_tools[static_cast<std::size_t>(m_mode)] = tool;
    m_pickDoor = false;
    m_door.reset();
    m_trace.clear();
    rebuild();
}

void StructureEditor::nextTool()
{
    const std::vector<Tool> tools = toolsOf(m_mode);
    if (tools.empty())
        return;
    if (m_mode == Mode::Doors && !m_pickDoor && tool() == tools.back()) {
        m_pickDoor = true;
        m_trace.clear();
        rebuild();
        return;
    }
    const auto it = std::find(tools.begin(), tools.end(), tool());
    setTool(m_pickDoor || it == tools.end() || it + 1 == tools.end() ? tools.front() : *(it + 1));
}

void StructureEditor::edit(Change change)
{
    if (map())
        m_host.edit(std::move(change));
}

void StructureEditor::reset()
{
    m_trace.clear();
    m_selecting = false;
    m_selection.reset();
    m_door.reset();
    mapChanged();
}

void StructureEditor::mapChanged(std::optional<Point> shift)
{
    if (shift) {
        if (m_selection)
            m_selection->x += shift->x, m_selection->y += shift->y;
        m_anchor = {m_anchor.x + shift->x, m_anchor.y + shift->y};
    }
    const Dungeon* d = map();
    if (m_door && (!d || !d->findDoor(*m_door)))
        m_door.reset();
    m_anomalies = d ? findMapAnomalies(*d) : std::vector<Anomaly>{};
    rebuild();
}

// --- Events ----------------------------------------------------------------------

bool StructureEditor::handle(const sf::Event& event, sf::Vector2f mouseCell, bool onMap)
{
    if (m_bar.handle(event))
        return true;
    const Point cell = cellAt(mouseCell);
    if (event.is<sf::Event::MouseMoved>()) {
        m_hover = cell;
        m_hovering = onMap;
        if (m_trace.active())
            m_trace.extend(cell);
        if (m_selecting && !(m_selection && *m_selection == between(m_anchor, cell))) {
            m_selection = between(m_anchor, cell);
            rebuild();
        }
        return false;
    }
    if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>()) {
        if (!active() || !onMap || press->button != sf::Mouse::Button::Left || !map())
            return false;
        if (m_mode == Mode::Select) {
            m_selecting = true;
            m_anchor = cell;
            m_selection = Rect{cell.x, cell.y, 1, 1};
            rebuild();
        } else if (m_mode == Mode::Doors && m_pickDoor) {
            const Door* door = doorAt(*map(), cell);
            m_door = door ? std::optional<int>(door->id) : std::nullopt;
            rebuild();
        } else {
            m_trace.begin(cell);
        }
        return true;
    }
    if (const auto* release = event.getIf<sf::Event::MouseButtonReleased>(); release && release->button == sf::Mouse::Button::Left) {
        if (m_trace.active()) {
            Stroke stroke{tool(), m_trace.cells()};
            m_trace.clear();
            edit([stroke = std::move(stroke)](Dungeon& d) { return applyStroke(d, stroke); });
            return true;
        }
        if (m_selecting) {
            m_selecting = false;
            return true;
        }
        return false;
    }
    if (const auto* key = event.getIf<sf::Event::KeyPressed>()) {
        if (key->control || key->alt)
            return false;
        using Key = sf::Keyboard::Key;
        using Scan = sf::Keyboard::Scan;
        // By their place on the keyboard: on an AZERTY one, they need Shift.
        static constexpr Scan digits[] = {Scan::Num0, Scan::Num1, Scan::Num2, Scan::Num3, Scan::Num4, Scan::Num5};
        static constexpr Scan pad[] = {Scan::Numpad0, Scan::Numpad1, Scan::Numpad2, Scan::Numpad3, Scan::Numpad4, Scan::Numpad5};
        for (int m = 0; m < ModeCount; ++m)
            if (key->scancode == digits[m] || key->scancode == pad[m]) {
                setMode(static_cast<Mode>(m));
                return true;
            }
        if (!active())
            return false;
        if (key->code == Key::Escape) {
            if (m_trace.active())
                m_trace.clear();
            else if (m_selection)
                m_selection.reset(), m_selecting = false;
            else if (m_door)
                m_door.reset();
            else
                m_mode = Mode::None;
            rebuild();
            return true;
        }
        if (key->code == Key::Tab) {
            nextTool();
            return true;
        }
        if (key->code == Key::Delete || key->code == Key::Backspace) {
            if (m_selection)
                edit([area = *m_selection](Dungeon& d) { return fillArea(d, area, Fill::Erase); });
            else if (m_door)
                edit([id = *m_door](Dungeon& d) { return deleteDoor(d, id); });
            return true;
        }
    }
    return false;
}

// --- Bar -------------------------------------------------------------------------

void StructureEditor::rebuild()
{
    std::vector<Toolbar::Item> modes;
    for (int m = 0; m < ModeCount; ++m) {
        const auto mode = static_cast<Mode>(m);
        modes.push_back({std::to_string(m) + " · " + label(mode), [this, mode] { setMode(mode); }, [this, mode] { return m_mode == mode; }});
    }
    if (active()) {
        const std::size_t count = m_anomalies.size();
        modes.push_back({count == 0 ? "Aucune anomalie" : std::to_string(count) + (count > 1 ? " anomalies" : " anomalie"),
            [this] {
                m_showAnomalies = !m_showAnomalies;
                rebuild();
            },
            [this] { return m_showAnomalies && !m_anomalies.empty(); }, [this] { return !m_anomalies.empty(); }});
    }
    m_bar.setRow(0, std::move(modes));
    m_bar.clearRows(1);
    if (!active())
        return;
    m_bar.setRow(1, toolRow());
    if (m_mode == Mode::Select && m_selection)
        m_bar.setRow(2, selectionRow());
    else if (m_mode == Mode::Doors && m_pickDoor && m_door)
        m_bar.setRow(2, doorRow());
}

std::vector<Toolbar::Item> StructureEditor::toolRow()
{
    std::vector<Toolbar::Item> row;
    for (const Tool t : toolsOf(m_mode))
        row.push_back({label(t), [this, t] { setTool(t); }, [this, t] { return !m_pickDoor && tool() == t; }});
    if (m_mode == Mode::Doors)
        row.push_back({"Modifier", [this] {
                           m_pickDoor = true;
                           m_trace.clear();
                           rebuild();
                       },
            [this] { return m_pickDoor; }});
    row.push_back({hint(), {}, {}, {}, {}, theme::Muted});
    return row;
}

std::string StructureEditor::hint() const
{
    if (m_mode == Mode::Select)
        return "Glisser : sélectionner · Suppr : effacer · Échap : désélectionner";
    if (m_mode == Mode::Doors && m_pickDoor)
        return "Cliquez sur une porte pour la modifier";
    switch (tool()) {
    case Tool::RoomFloor: return "Rejoint la salle touchée, sinon en crée une";
    case Tool::CorridorFloor: return "Chaque tracé devient un couloir";
    case Tool::EraseFloor: return "Rend les cases à la roche";
    case Tool::AddWall: return "Le sol devient un mur";
    case Tool::RemoveWall: return "Le mur devient le sol voisin";
    case Tool::Opening: return "Perce le mur jusqu'au sol d'en face, 3 cases au plus";
    case Tool::WoodDoor:
    case Tool::IronDoor: return "La porte s'ajuste au passage";
    case Tool::RemoveDoor: return "Clic sur une porte pour la retirer";
    case Tool::Flood: return "Zones englouties";
    default: return "Clic gauche maintenu : peindre · Tab : outil suivant";
    }
}

std::string StructureEditor::describeCell(Point p) const
{
    const Dungeon& d = *map();
    std::string out = "Case (" + std::to_string(p.x) + ", " + std::to_string(p.y) + ") · ";
    if (!d.inside(p.x, p.y))
        return out + "hors de la carte";
    if (!d.isFloor(p.x, p.y))
        return out + (isWall(d, p) ? "mur" : "roche");
    if (const int room = d.roomAt(p.x, p.y); room >= 0)
        out += "salle n° " + std::to_string(room);
    else
        out += "couloir";
    static const char* const kinds[] = {"taillé", "arrondi", "naturel"};
    out += std::string(" · ") + kinds[std::min<int>(d.smoothness[p], 2)];
    if (d.water[p])
        out += " · inondé";
    if (const Door* door = doorAt(d, p))
        out += " · porte n° " + std::to_string(door->id);
    return out;
}

std::vector<Toolbar::Item> StructureEditor::selectionRow()
{
    const Dungeon* d = map();
    const Rect area = *m_selection;
    std::vector<Toolbar::Item> row;
    int floors = 0;
    std::set<int> rooms;
    for (int y = area.y; y < area.y + area.h; ++y)
        for (int x = area.x; x < area.x + area.w; ++x)
            if (d && d->isFloor(x, y)) {
                ++floors;
                if (const int room = d->roomAt(x, y); room >= 0)
                    rooms.insert(room);
            }
    if (!d)
        return row;
    // The role of the room first, when the selection lies in a single one: its
    // place must not change while it is clicked again and again.
    if (rooms.size() == 1) {
        const int id = *rooms.begin();
        const auto cycle = [this, id](int step) {
            const Dungeon* m = map();
            const Room* r = m ? m->findRoom(id) : nullptr;
            if (!r)
                return;
            const auto role = static_cast<Role>((static_cast<int>(r->role) + step + RoleCount) % RoleCount);
            edit([id, role](Dungeon& n) { return setRole(n, id, role); });
        };
        if (const Room* room = d->findRoom(id))
            row.push_back({std::string("Rôle : ") + label(room->role), [cycle] { cycle(1); }, {}, {}, [cycle] { cycle(-1); }});
    }
    for (int f = 0; f <= static_cast<int>(Fill::Natural); ++f) {
        const auto fill = static_cast<Fill>(f);
        row.push_back({label(fill), [this, fill] {
                           if (m_selection)
                               edit([area = *m_selection, fill](Dungeon& m) { return fillArea(m, area, fill); });
                       }});
    }
    row.push_back({area.w == 1 && area.h == 1 ? describeCell({area.x, area.y})
                                              : std::to_string(area.w) + " × " + std::to_string(area.h) + " · " + std::to_string(floors) + " sol(s)",
        {}, {}, {}, {}, theme::Muted});
    return row;
}

std::vector<Toolbar::Item> StructureEditor::doorRow()
{
    std::vector<Toolbar::Item> row;
    const Dungeon* d = map();
    const Door* door = d ? d->findDoor(*m_door) : nullptr;
    if (!door)
        return row;
    row.push_back({"Porte n° " + std::to_string(door->id) + " · " + (door->iron ? "fer" : "bois") + " · " + std::to_string(door->span) + " case(s)"});
    const auto change = [this](auto&& how) {
        return [this, how] {
            const Dungeon* m = map();
            const Door* current = m && m_door ? m->findDoor(*m_door) : nullptr;
            if (!current)
                return;
            Door next = *current;
            how(next);
            edit([next](Dungeon& n) { return editDoor(n, next); });
        };
    };
    row.push_back({door->iron ? "En bois" : "En fer", change([](Door& x) { x.iron = !x.iron; })});
    row.push_back({"Pivoter", change([](Door& x) { x.alongX = !x.alongX; })});
    row.push_back({"Plus étroite", change([](Door& x) { x.span = std::max(1, x.span - 1); }), {}, [span = door->span] { return span > 1; }});
    row.push_back({"Plus large", change([](Door& x) { x.span = std::min(WidestDoor, x.span + 1); })});
    row.push_back({"Supprimer", [this] {
                       if (m_door)
                           edit([id = *m_door](Dungeon& n) { return deleteDoor(n, id); });
                   }});
    // Its anomalies, explained where it is edited.
    for (const Anomaly& a : m_anomalies)
        if (a.target == Anomaly::Target::Door && a.id == door->id)
            row.push_back({a.reason, {}, {}, {}, {}, sf::Color(232, 110, 92)});
    return row;
}

// --- Drawing ---------------------------------------------------------------------

std::vector<const Anomaly*> StructureEditor::anomaliesAt(Point p) const
{
    std::vector<const Anomaly*> out;
    for (const Anomaly& a : m_anomalies)
        if (a.area && contains(*a.area, p))
            out.push_back(&a);
    return out;
}

void StructureEditor::drawOverMap(sf::RenderTarget& target, const std::function<sf::Vector2f(sf::Vector2f)>& toScreen, sf::Vector2f mouse, bool onMap, float time)
{
    const Dungeon* d = map();
    if (!active() || !d)
        return;
    Painter paint(toScreen);
    const float pulse = 0.75f + 0.25f * std::sin(time * 4.f);

    if (m_showAnomalies)
        for (const Anomaly& a : m_anomalies)
            if (a.area) {
                paint.fill(*a.area, sf::Color(220, 60, 50, 34));
                paint.outline(*a.area, sf::Color(232, 80, 64, static_cast<std::uint8_t>(200.f * pulse)), 2.f);
            }

    // What the tool would do: along the stroke, or under the mouse.
    const bool painting = m_mode != Mode::Select && !(m_mode == Mode::Doors && m_pickDoor);
    if (painting && (m_trace.active() || (m_hovering && onMap))) {
        const Stroke stroke{tool(), m_trace.active() ? m_trace.cells() : std::vector<Point>{m_hover}};
        const Plan planned = plan(*d, stroke);
        const sf::Color color = previewColor(stroke.tool);
        for (const Point p : planned.cells)
            paint.fill({p.x, p.y, 1, 1}, color);
        for (const Door& door : planned.doors) {
            paint.fill(boundsOf(door), color);
            paint.outline(boundsOf(door), theme::Gold, 2.f);
        }
        if (planned.cells.empty() && planned.doors.empty() && !m_trace.active())
            paint.outline({m_hover.x, m_hover.y, 1, 1}, sf::Color(220, 210, 190, 110), 1.5f); // nothing to do here
    }
    if (m_selection) {
        paint.fill(*m_selection, sf::Color(214, 170, 92, 38));
        paint.outline(*m_selection, theme::Gold, 2.f);
    }
    if (m_door)
        if (const Door* door = d->findDoor(*m_door))
            paint.outline(boundsOf(*door), sf::Color(255, 226, 150, static_cast<std::uint8_t>(255.f * pulse)), 3.f);
    if (m_mode == Mode::Doors && m_pickDoor && m_hovering && onMap)
        if (const Door* door = doorAt(*d, m_hover))
            paint.outline(boundsOf(*door), theme::Gold, 1.5f);
    paint.draw(target);

    if (!onMap || m_trace.active())
        return;
    if (m_selecting && m_selection) {
        drawTooltip(target, m_fonts, mouse, std::to_string(m_selection->w) + " × " + std::to_string(m_selection->h));
        return;
    }
    if (m_showAnomalies)
        if (const std::vector<const Anomaly*> here = anomaliesAt(m_hover); !here.empty())
            drawTooltip(target, m_fonts, mouse, here.size() > 1 ? std::to_string(here.size()) + " anomalies" : "Anomalie", here.front()->reason);
}

} // namespace dg
