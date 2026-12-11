#pragma once

#include "dg/ui/Form.hpp"

#include <string>

namespace dg {

// Menu on the left of the window: buttons and text fields over old stone. Each
// program derives its own from it.
class SidePanel : public Form {
public:
    static constexpr float Width = 344.f, Left = 26.f, Inner = Width - 2.f * Left;

    SidePanel(const Fonts& fonts, std::string title);

    // Returns true when the event was used.
    bool handle(const sf::Event& event);
    void draw(sf::RenderTarget& target, float height) const;

protected:
    // Everything but the title, the buttons and the fields.
    virtual void drawContent(sf::RenderTarget& target, float height) const = 0;
    void drawLine(sf::RenderTarget& target, float y, const std::string& name, const std::string& value) const;

private:
    std::string m_title;
    sf::Texture m_stone;
};

} // namespace dg
