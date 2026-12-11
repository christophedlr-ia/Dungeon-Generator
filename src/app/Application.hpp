#pragma once

#include "dg/ui/MapWindow.hpp"
#include "gen/Generator.hpp"
#include "ui/Panel.hpp"

#include <filesystem>
#include <future>
#include <optional>
#include <string>

namespace dg {

class Application : public MapWindow {
public:
    Application(const std::filesystem::path& executable, const std::string& seedCode);

private:
    struct Result {
        Dungeon dungeon;
        Draft draft;
    };

    Panel m_panel;
    Seed m_wanted;                 // latest request
    bool m_pending = false;        // m_wanted is not being worked on yet
    std::future<Result> m_job;
    std::optional<Dungeon> m_dungeon;
    bool m_names = false;

    bool handle(const sf::Event& event) override;
    void update(float dt) override;
    void drawOverMap(sf::RenderTarget& target) override;
    void drawPanel(sf::RenderTarget& target, float height) override { m_panel.draw(target, height); }

    void request(const Seed& seed);
    void requestRandom();
    void exportMap();
    void drawLabels(sf::RenderTarget& target);
    void drawRoomTooltip(sf::RenderTarget& target);
};

} // namespace dg
