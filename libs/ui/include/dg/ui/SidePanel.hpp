#pragma once

#include "dg/ui/TextField.hpp"
#include "dg/ui/Widgets.hpp"

#include <functional>
#include <string>
#include <vector>

namespace dg {

// Menu on the left of the window: buttons and text fields over old stone. Each
// program derives its own from it.
class SidePanel {
public:
    static constexpr float Width = 344.f, Left = 26.f, Inner = Width - 2.f * Left;

    SidePanel(const Fonts& fonts, std::string title);
    virtual ~SidePanel() = default;
    SidePanel(const SidePanel&) = delete; // the buttons refer to it
    SidePanel& operator=(const SidePanel&) = delete;

    // Returns true when the event was used.
    bool handle(const sf::Event& event);
    void update(float dt) { m_time += dt; }
    void draw(sf::RenderTarget& target, float height) const;

protected:
    struct Field {
        sf::FloatRect rect;
        TextField input;
        std::function<void()> submit;             // Enter
        std::function<std::string()> original;    // what Escape brings back
    };

    const Fonts& m_fonts;
    // Filled once, in the constructor.
    std::vector<Button> m_buttons;
    std::vector<Field> m_fields;
    float m_time = 0.f;

    // Everything but the title, the buttons and the fields.
    virtual void drawContent(sf::RenderTarget& target, float height) const = 0;
    void drawLine(sf::RenderTarget& target, float y, const std::string& name, const std::string& value) const;

private:
    std::string m_title;
    sf::Texture m_stone;
    sf::Vector2f m_mouse{-1.f, -1.f};
};

} // namespace dg
