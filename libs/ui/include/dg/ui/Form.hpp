#pragma once

#include "dg/ui/TextField.hpp"
#include "dg/ui/Widgets.hpp"

#include <functional>
#include <string>
#include <vector>

namespace dg {

// Buttons and text fields. Their positions are relative to the area they are in.
class Form {
public:
    explicit Form(const Fonts& fonts) : m_fonts(fonts) {}
    virtual ~Form() = default;
    Form(const Form&) = delete; // the buttons refer to it
    Form& operator=(const Form&) = delete;

    void update(float dt) { m_time += dt; }

protected:
    struct Field {
        sf::FloatRect rect;
        TextField input;
        std::function<void()> submit;             // Enter
        std::function<std::string()> original;    // what Escape brings back
        std::function<bool()> enabled = {};       // hidden otherwise
    };

    const Fonts& m_fonts;
    // Filled once, in the constructor.
    std::vector<Button> m_buttons;
    std::vector<Field> m_fields;
    float m_time = 0.f;

    // Returns true when the event was used.
    bool handleWidgets(const sf::Event& event, const sf::FloatRect& area);
    void drawWidgets(sf::RenderTarget& target) const;

private:
    sf::Vector2f m_mouse{-1.f, -1.f}; // in the area
};

} // namespace dg
