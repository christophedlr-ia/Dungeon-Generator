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
        std::function<void()> addPortion;
        std::function<void()> addRoom;
        std::function<void()> addCorridor;
        std::function<void()> blankMap;
        std::function<void(const std::string&)> useSeed;
        std::function<void(Algorithm)> setAlgorithm;
        std::function<void(DungeonSize)> setSize;
        std::function<void()> toggleHybrid;
        // In a hybrid: none, small, medium, large, then none again.
        std::function<void(Algorithm)> cyclePart;
        std::function<void(Algorithm)> removePart;
        std::function<void()> toggleNames;
        std::function<void()> recenter;
        std::function<void()> exportMap;
    };

    Panel(const Fonts& fonts, Actions actions);

    void show(const Dungeon& dungeon);
    // The settings in use, whose dungeon may not be ready yet.
    void setWanted(const Seed& seed);
    void update(float dt);
    void setNamesShown(bool shown) { m_namesShown = shown; }

private:
    Actions m_actions;
    bool m_namesShown = false;
    float m_copiedUntil = 0.f;
    std::string m_name;
    Seed m_current, m_wanted;
    std::vector<std::pair<std::string, std::string>> m_facts;

    std::string currentCode() const;
    void drawContent(sf::RenderTarget& target, float height) const override;
};

} // namespace dg
