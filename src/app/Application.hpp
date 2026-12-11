#pragma once

#include "dg/ui/MapWindow.hpp"
#include "app/Placement.hpp"
#include "app/StructureEditor.hpp"
#include "gen/Generator.hpp"
#include "ui/Panel.hpp"
#include "ui/CorridorDialog.hpp"
#include "ui/PortionDialog.hpp"
#include "ui/RoomDialog.hpp"

#include <filesystem>
#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

namespace dg {

class Application : public MapWindow {
public:
    Application(const std::filesystem::path& executable, const std::string& seedCode);

private:
    struct Result {
        Dungeon dungeon;
        Draft draft;
    };

    enum class Change { New, Place, Edit, Undo, Redo };
    // What the map was before or after a change. `shift` is where the corner of
    // the map before is on the map after; none when these are two other maps.
    // `area` holds the cells which differ when the map has kept its size: only
    // they are drawn again.
    struct Step {
        Dungeon dungeon;
        std::optional<Point> shift;
        std::optional<Rect> area = {};
    };

    Panel m_panel;
    PortionDialog m_portionDialog;
    RoomDialog m_roomDialog;
    CorridorDialog m_corridorDialog;
    Seed m_wanted;                 // latest request
    // The map being made, then what to do once it is there: the latest request.
    std::future<Result> m_job;
    Change m_change = Change::New;
    std::optional<Point> m_shift;
    std::function<void()> m_next;
    bool m_nextIsNew = false;
    std::optional<Placement> m_placement;
    std::vector<Step> m_past, m_future;
    std::optional<Dungeon> m_dungeon;
    bool m_names = false;
    StructureEditor m_editor;
    // Numbers of the props and lights of the map in the scene, which keep
    // theirs as long as they stay: the others need not be drawn again.
    std::vector<int> m_propKeys, m_lightKeys;
    int m_nextKey = 0;
    // While editing, what has no light yet must show all the same.
    bool m_editLight = false;

    bool handle(const sf::Event& event) override;
    void update(float dt) override;
    void drawOverMap(sf::RenderTarget& target) override;
    void drawPanel(sf::RenderTarget& target, float height) override;

    void request(const Seed& seed);
    void requestRandom();
    void requestBlank();
    // The whole map changes, behind the veil.
    void renew(std::function<Dungeon()> make);
    enum class Element { Portion, Room, Corridor };
    void choose(Element element);
    ElementDialog* openDialog(); // null when there is none
    void setElement();
    void undo();
    void redo();
    // Changes made by hand. Unless the map grows, only what changes is drawn
    // again, at once.
    void edit(StructureEditor::Change change);
    void applyLocal(Dungeon next, const Rect& area);
    void travel(std::vector<Step>& from, std::vector<Step>& to, Change change);
    bool mouseOverMap() const;
    // Makes a map and its picture aside.
    void start(Change change, std::optional<Point> shift, std::function<Dungeon()> make);
    void finish(Result result);
    void exportMap();
    void drawPlacement(sf::RenderTarget& target);
    void drawLabels(sf::RenderTarget& target);
    void drawRoomTooltip(sf::RenderTarget& target);
};

} // namespace dg
