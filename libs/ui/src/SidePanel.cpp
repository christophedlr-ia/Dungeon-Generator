#include "dg/ui/SidePanel.hpp"

#include <utility>

namespace dg {

SidePanel::SidePanel(const Fonts& fonts, std::string title) : Form(fonts), m_title(std::move(title)), m_stone(stoneTexture()) {}

bool SidePanel::handle(const sf::Event& event)
{
    return handleWidgets(event, {{0.f, 0.f}, {Width, 1e6f}});
}

void SidePanel::draw(sf::RenderTarget& target, float height) const
{
    sf::RectangleShape back({Width, height});
    back.setTexture(&m_stone);
    target.draw(back);
    drawFrame(target, {{7.f, 7.f}, {Width - 14.f, height - 14.f}}, theme::Bronze);
    drawText(target, m_fonts.title, utf8(m_title), 34, {Width / 2.f, 22.f}, theme::Gold, Align::Center);
    drawOrnament(target, Width / 2.f, 78.f, Inner / 2.f, theme::Bronze);
    drawContent(target, height);
    drawWidgets(target);
}

void SidePanel::drawLine(sf::RenderTarget& target, float y, const std::string& name, const std::string& value) const
{
    drawText(target, m_fonts.regular, utf8(name), 17, {Left, y}, theme::Muted);
    const sf::Text text(m_fonts.bold, utf8(value), 17);
    drawText(target, m_fonts.bold, utf8(value), 17, {Width - Left - text.getLocalBounds().size.x - 2.f, y}, theme::Text);
}

} // namespace dg
