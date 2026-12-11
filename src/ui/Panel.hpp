#pragma once

#include "dg/ui/SidePanel.hpp"
#include "gen/Dungeon.hpp"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace dg {

// Menu of the generator: seed, generation settings and facts about the dungeon.
class Panel : public SidePanel {
public:
    struct Actions {
        std::function<void()> newDungeon;
        std::function<void(const std::string&)> useSeed;
        std::function<void(Algorithm)> setAlgorithm;
        std::function<void(DungeonSize)> setSize;
        std::function<void()> toggleNames;
        std::function<void()> recenter;
        std::function<void()> exportMap;
    };

    Panel(const Fonts& fonts, Actions actions);

    void show(const Dungeon& dungeon);
    void update(float dt);
    void setNamesShown(bool shown) { m_namesShown = shown; }

private:
    Actions m_actions;
    bool m_namesShown = false;
    float m_copiedUntil = 0.f;
    std::string m_name;
    Seed m_current;
    std::vector<std::pair<std::string, std::string>> m_facts;

    void drawContent(sf::RenderTarget& target, float height) const override;
};

} // namespace dg
