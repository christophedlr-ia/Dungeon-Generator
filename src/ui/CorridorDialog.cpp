#include "ui/CorridorDialog.hpp"

#include <algorithm>
#include <utility>

namespace dg {

CorridorDialog::CorridorDialog(const Fonts& fonts, std::function<void(Result)> accept)
    : ElementDialog(fonts, "Nouveau couloir", 32, true, std::move(accept))
{
    float y = addChoice(Top, "Type", 3, 34.f, CorridorKindCount, m_request.kind);
    y = addChoice(y, "Forme", 3, 34.f, CorridorShapeCount, m_request.shape);
    y = addNumbers(y, {"Longueur", &m_request.length, 1, MostCorridorLength}, {"Largeur", &m_request.width, 1, MostCorridorWidth});
    m_hintY = addOrientation(y, m_request.turns, m_request.mirrored) - 2.f;
}

std::function<Dungeon()> CorridorDialog::maker(const std::string& text)
{
    m_request.text = text;
    return [request = m_request] { return generateCorridor(request); };
}

std::string CorridorDialog::facts(const Dungeon& d) const
{
    const auto floors = std::count_if(d.cells.begin(), d.cells.end(), [](Cell c) { return c != Cell::Rock; });
    return counted(static_cast<std::size_t>(floors), "case");
}

std::string CorridorDialog::hint() const
{
    return m_request.shape == CorridorShape::Winding ? "« Relancer » change le tracé" : "";
}

} // namespace dg
