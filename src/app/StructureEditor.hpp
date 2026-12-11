#pragma once

#include "dg/map/Anomaly.hpp"
#include "dg/ui/Toolbar.hpp"
#include "dg/ui/Trace.hpp"
#include "gen/Edit.hpp"

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace dg {

// Changes of the structure by hand, with the mouse: floors, walls, doors, nature
// of the floors, and selection of cells. Shows what a change would do before it
// is made, and points out the anomalies of the map without fixing any.
class StructureEditor {
public:
    enum class Mode { None, Floors, Walls, Doors, Nature, Select };
    static constexpr int ModeCount = 6;

    using Change = std::function<EditResult(Dungeon&)>;
    struct Host {
        std::function<const Dungeon*()> dungeon; // null while there is none
        std::function<bool()> busy;              // another change is under way
        std::function<void(Change)> edit;        // makes it, so that it can be undone
    };

    StructureEditor(const Fonts& fonts, Host host);

    bool active() const { return m_mode != Mode::None; }
    void setMode(Mode mode);
    void setArea(const sf::FloatRect& map) { m_bar.setArea(map); }
    bool overBar(sf::Vector2f mouse) const { return m_bar.contains(mouse); }

    // `cell`: where the mouse is on the map, in cells; `onMap`: whether it is
    // over the map rather than over a menu. Returns true when the event was used.
    bool handle(const sf::Event& event, sf::Vector2f cell, bool onMap);
    // The map has changed; `shift` is where its former corner now is.
    void mapChanged(std::optional<Point> shift = {});
    // Another map altogether.
    void reset();

    // `toScreen`: from cells on the map to pixels of the window.
    void drawOverMap(sf::RenderTarget& target, const std::function<sf::Vector2f(sf::Vector2f)>& toScreen, sf::Vector2f mouse, bool onMap, float time);
    void drawBar(sf::RenderTarget& target) const { m_bar.draw(target); }

private:
    const Fonts& m_fonts;
    Host m_host;
    Toolbar m_bar;
    Mode m_mode = Mode::None;
    std::array<Tool, ModeCount> m_tools{};
    bool m_pickDoor = false; // doors: "Modifier"
    Trace m_trace;
    Point m_hover;
    bool m_hovering = false;
    // Selection: a rectangle of cells, still being drawn while `m_selecting`.
    std::optional<Rect> m_selection;
    Point m_anchor;
    bool m_selecting = false;
    std::optional<int> m_door;
    std::vector<Anomaly> m_anomalies;
    bool m_showAnomalies = true;

    const Dungeon* map() const { return m_host.dungeon(); }
    Tool tool() const { return m_tools[static_cast<std::size_t>(m_mode)]; }
    void setTool(Tool tool);
    void nextTool();
    void edit(Change change);
    void rebuild();
    std::vector<Toolbar::Item> toolRow();
    std::vector<Toolbar::Item> selectionRow();
    std::vector<Toolbar::Item> doorRow();
    std::string hint() const;
    std::string describeCell(Point p) const;
    std::vector<const Anomaly*> anomaliesAt(Point p) const;
};

} // namespace dg
