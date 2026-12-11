#include "ui/PortionDialog.hpp"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace dg {

namespace {
constexpr int MaxRooms = 99;
} // namespace

PortionDialog::PortionDialog(const Fonts& fonts, std::function<void(Result)> accept)
    : ElementDialog(fonts, "Nouvelle portion", 16, false, std::move(accept))
{
    float y = addChoice(Top, "Algorithme", 2, 26.f, AlgorithmCount, m_request.algorithm);
    static const char* const sizes[] = {"Petite", "Moyenne", "Grande"};
    y = addChoice(y, "Taille", 3, 34.f, 3, [](int i) { return std::string(sizes[i]); }, [this] { return static_cast<int>(m_request.size); },
        [this](int i) { m_request.size = static_cast<DungeonSize>(i); });

    addHeading("Salles", {Left, y}, Left + Inner);
    const auto able = [this] { return countable(); };
    const float row = y + Row;
    m_fields.push_back({{{Left + 44.f, row}, {70.f, 36.f}}, TextField(2, TextField::Accepts::Digits), [this] { request(); },
        [this] { return m_request.rooms > 0 ? std::to_string(m_request.rooms) : std::string(); }, able});
    m_buttons.push_back({{{Left, row}, {38.f, 36.f}}, "-", [this] { addRooms(-1); }, {}, false, {}, {}, able});
    m_buttons.push_back({{{Left + 120.f, row}, {38.f, 36.f}}, "+", [this] { addRooms(1); }, {}, false, {}, {}, able});
    m_buttons.push_back({{{Left + Inner - 122.f, row}, {122.f, 36.f}}, "Automatique",
        [this] {
            m_fields[0].input.setText("");
            request();
        },
        [this] { return m_fields[0].input.text().empty(); }, false, {}, {}, able});
    m_hintY = row + 42.f;
}

void PortionDialog::open(bool entrance, bool throne)
{
    m_request.entrance = entrance;
    m_request.throne = throne;
    openAgain();
}

int PortionDialog::wanted() const
{
    return std::atoi(m_fields[0].input.text().c_str());
}

void PortionDialog::addRooms(int more)
{
    const int now = wanted() == 0 && shown() ? static_cast<int>(shown()->rooms.size()) : wanted();
    m_fields[0].input.setText(std::to_string(std::clamp(now + more, 1, MaxRooms)));
    m_fields[0].input.blur();
    request();
}

std::function<Dungeon()> PortionDialog::maker(const std::string& text)
{
    m_request.text = text;
    m_request.rooms = wanted();
    if (m_request.rooms == 0)
        m_fields[0].input.setText("");
    return [request = m_request] { return generatePortion(request); };
}

std::string PortionDialog::facts(const Dungeon& d) const
{
    std::string out = counted(d.rooms.size(), "salle");
    if (countable() && m_request.rooms > 0 && static_cast<int>(d.rooms.size()) != m_request.rooms)
        out += " (" + counted(static_cast<std::size_t>(m_request.rooms), "souhaitée") + ")";
    return out + " · " + counted(d.corridors.size(), "couloir") + " · " + counted(d.doors.size(), "porte")
        + " · " + std::to_string(d.width()) + " × " + std::to_string(d.height()) + " cases";
}

} // namespace dg
