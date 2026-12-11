#pragma once

#include "dg/ui/MapWindow.hpp"
#include "app/Placement.hpp"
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

    enum class Change { New, Place, Undo, Redo };
    // What the map was before or after a change. `shift` is where the corner of
    // the map before is on the map after; none when these are two other maps.
    struct Step {
        Dungeon dungeon;
        std::optional<Point> shift;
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
    // Makes a map and its picture aside.
    void start(Change change, std::optional<Point> shift, std::function<Dungeon()> make);
    void finish(Result result);
    void exportMap();
    void drawPlacement(sf::RenderTarget& target);
    void drawLabels(sf::RenderTarget& target);
    void drawRoomTooltip(sf::RenderTarget& target);
};

} // namespace dg
