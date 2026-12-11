#include "ui/RoomDialog.hpp"

#include <iterator>
#include <utility>

namespace dg {

RoomDialog::RoomDialog(const Fonts& fonts, std::function<void(Result)> accept)
    : ElementDialog(fonts, "Nouvelle salle", 32, true, std::move(accept))
{
    float y = addChoice(Top, "Type", 2, 25.f, RoleCount, m_request.role);
    static const char* const shapes[] = {"Rectangle", "Octogone", "Ellipse", "Losange", "Croix", "Équerre", "Té", "Anneau", "Composite", "Caverne", "Polygone", "Irrégulière"};
    static_assert(std::size(shapes) == ShapeCount);
    y = addChoice(y, "Forme", 3, 25.f, ShapeCount, [](int i) { return std::string(shapes[i]); }, [this] { return static_cast<int>(m_request.shape); },
        [this](int i) { m_request.shape = static_cast<Shape>(i); });
    y = addNumbers(y, {"Largeur", &m_request.width, 3, MostRoomSide}, {"Hauteur", &m_request.height, 3, MostRoomSide});
    m_hintY = addOrientation(y, m_request.turns, m_request.mirrored) - 6.f;
}

void RoomDialog::open(bool entrance, bool throne)
{
    m_entrance = entrance;
    m_throne = throne;
    openAgain();
}

std::function<Dungeon()> RoomDialog::maker(const std::string& text)
{
    m_request.text = text;
    return [request = m_request] { return generateRoom(request); };
}

std::string RoomDialog::facts(const Dungeon& d) const
{
    const Room& room = d.rooms.front();
    return std::string("Forme : ") + label(room.shape) + " · " + std::to_string(room.bounds.w) + " × " + std::to_string(room.bounds.h) + " · " + counted(room.cells.size(), "case");
}

std::string RoomDialog::hint() const
{
    if (shown() && shown()->rooms.front().shape != m_request.shape)
        return "Trop petite pour cette forme";
    if (m_request.role == Role::Entrance && m_entrance)
        return "La carte a déjà une entrée";
    if (m_request.role == Role::Boss && m_throne)
        return "La carte a déjà une salle du trône";
    return {};
}

} // namespace dg
