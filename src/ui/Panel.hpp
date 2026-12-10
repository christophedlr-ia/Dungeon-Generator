#pragma once

#include "gen/Dungeon.hpp"
#include "ui/TextField.hpp"
#include "ui/Theme.hpp"

#include <functional>
#include <vector>

namespace dg {

// Menu on the left: seed, generation settings and facts about the dungeon.
class Panel {
public:
    static constexpr float Width = 344.f;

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
    void setNamesShown(bool shown) { m_namesShown = shown; }
    // Returns true when the event was used.
    bool handle(const sf::Event& event);
    void update(float dt) { m_time += dt; }
    void draw(sf::RenderTarget& target, float height) const;

private:
    struct Button {
        sf::FloatRect rect;
        std::string text;
        std::function<void()> action;
        std::function<bool()> active; // drawn as selected
        bool primary = false;
    };

    const Fonts& m_fonts;
    Actions m_actions;
    TextField m_seed;
    std::vector<Button> m_buttons;
    sf::FloatRect m_seedRect;
    sf::Vector2f m_mouse{-1.f, -1.f};
    sf::Texture m_stone;
    float m_time = 0.f;
    float m_copiedAt = -10.f;
    bool m_namesShown = false;

    std::string m_name;
    Seed m_current;
    std::vector<std::pair<std::string, std::string>> m_facts;

    void submit();
    void drawButton(sf::RenderTarget& target, const Button& button) const;
};

} // namespace dg
