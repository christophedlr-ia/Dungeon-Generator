#include "dg/ui/Toolbar.hpp"

#include <algorithm>
#include <utility>

namespace dg {

namespace {
constexpr unsigned TextSize = 15;
} // namespace

void Toolbar::setArea(const sf::FloatRect& map)
{
    if (map == m_area)
        return;
    m_area = map;
    layout();
}

void Toolbar::setRow(std::size_t row, std::vector<Item> items)
{
    if (m_rows.size() <= row)
        m_rows.resize(row + 1);
    m_rows[row] = std::move(items);
    layout();
}

void Toolbar::clearRows(std::size_t from)
{
    if (m_rows.size() > from)
        m_rows.resize(from);
    layout();
}

void Toolbar::layout()
{
    // A button may change the rows: it must not be destroyed while it acts.
    if (m_handling) {
        m_stale = true;
        return;
    }
    m_buttons.clear();
    m_labels.clear();
    const float right = m_area.size.x - Margin;
    float x = Margin, y = Margin;
    bool any = false;
    for (const std::vector<Item>& row : m_rows) {
        if (row.empty())
            continue;
        if (any)
            y += Height + Gap;
        x = Margin;
        for (const Item& item : row) {
            const sf::Font& font = item.action ? m_fonts.bold : m_fonts.regular;
            const float w = sf::Text(font, utf8(item.text), TextSize + 1).getLocalBounds().size.x + (item.action ? 26.f : 8.f);
            if (x > Margin && x + w > right) { // wraps
                x = Margin;
                y += Height + Gap;
            }
            if (item.action)
                m_buttons.push_back({{{x, y}, {w, Height}}, item.text, item.action, item.active, false, {}, item.alternate, item.enabled});
            else
                m_labels.push_back({{x + 4.f, y + (Height - static_cast<float>(TextSize) * 1.3f) / 2.f}, item.text, item.color});
            x += w + Gap;
            any = true;
        }
    }
    m_shown = any;
    m_box = {m_area.position, {m_area.size.x, any ? y + Height + Margin : 0.f}};
}

bool Toolbar::handle(const sf::Event& event)
{
    if (!m_shown)
        return false;
    // Clicks in the gaps of the bar do not reach the map either.
    m_handling = true;
    const bool used = handleWidgets(event, m_box);
    m_handling = false;
    if (std::exchange(m_stale, false))
        layout();
    return used;
}

void Toolbar::draw(sf::RenderTarget& target) const
{
    if (!m_shown)
        return;
    sf::RectangleShape back(m_box.size);
    back.setPosition(m_box.position);
    back.setFillColor(sf::Color(14, 11, 14, 225));
    target.draw(back);
    sf::RectangleShape rule({m_box.size.x, 1.f});
    rule.setPosition({m_box.position.x, bottom() - 1.f});
    rule.setFillColor(theme::Bronze);
    target.draw(rule);

    // Form draws relative to the corner: move there first.
    sf::View view = target.getView();
    view.move(-m_box.position);
    target.setView(view);
    drawWidgets(target);
    for (const Label& label : m_labels)
        drawText(target, m_fonts.regular, utf8(label.text), TextSize, label.position, label.color);
    view.move(m_box.position);
    target.setView(view);
}

} // namespace dg
