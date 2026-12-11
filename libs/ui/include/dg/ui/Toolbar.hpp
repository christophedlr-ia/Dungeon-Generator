#pragma once

#include "dg/ui/Form.hpp"

#include <functional>
#include <string>
#include <vector>

namespace dg {

// Strip of tools along the top of the map, in rows which wrap when the window
// is narrow. Each row holds buttons and plain text; programs fill the rows and
// change them whenever what they show changes.
class Toolbar : public Form {
public:
    static constexpr float Margin = 10.f, Gap = 6.f, Height = 30.f;

    struct Item {
        std::string text;                     // UTF-8
        std::function<void()> action = {};    // none: plain text
        std::function<bool()> active = {};    // drawn as selected
        std::function<bool()> enabled = {};   // dimmed otherwise
        std::function<void()> alternate = {}; // right click
        sf::Color color = theme::Text;        // of plain text
    };

    explicit Toolbar(const Fonts& fonts) : Form(fonts) {}

    // Where the map lies in the window: the bar spreads over its top.
    void setArea(const sf::FloatRect& map);
    // Rows which are not set stay empty.
    void setRow(std::size_t row, std::vector<Item> items);
    void clearRows(std::size_t from = 0);

    // Returns true when the event was used.
    bool handle(const sf::Event& event);
    bool contains(sf::Vector2f point) const { return m_shown && m_box.contains(point); }
    float bottom() const { return m_box.position.y + m_box.size.y; }
    void draw(sf::RenderTarget& target) const;

private:
    struct Label {
        sf::Vector2f position; // from the corner of the bar
        std::string text;
        sf::Color color;
    };
    sf::FloatRect m_area, m_box;
    std::vector<std::vector<Item>> m_rows;
    std::vector<Label> m_labels;
    bool m_shown = false;
    bool m_handling = false, m_stale = false;

    void layout();
};

} // namespace dg
