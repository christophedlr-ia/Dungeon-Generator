#include "gen/Dungeon.hpp"

namespace dg {

std::string Dungeon::ascii() const
{
    std::string out;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            char c = ' ';
            if (at(x, y) == Cell::Corridor)
                c = ':';
            else if (at(x, y) == Cell::Room)
                c = water[index(x, y)] ? '~' : '.';
            for (const Door& d : doors) {
                const int along = d.alongX ? x - d.pos.x : y - d.pos.y;
                const int across = d.alongX ? y - d.pos.y : x - d.pos.x;
                if (across == 0 && along >= 0 && along < d.span)
                    c = '+';
            }
            out += c;
        }
        out += '\n';
    }
    return out;
}

const char* label(Shape shape)
{
    static const char* const names[] = {"rectangle", "octogone", "ellipse", "losange", "croix", "équerre", "té", "anneau", "composite", "caverne", "polygone", "irrégulière"};
    return names[static_cast<int>(shape)];
}

const char* label(Role role)
{
    static const char* const names[] = {"Entrée", "Salle du trône maudit", "Trésor", "Grande salle", "Crypte", "Bibliothèque interdite",
        "Chambre rituelle", "Ossuaire", "Salle engloutie", "Salle de garde", "Grotte"};
    return names[static_cast<int>(role)];
}

const char* label(Algorithm algorithm)
{
    static const char* const names[] = {"Partition", "Dispersion", "Cavernes", "Voronoï", "Marche aléatoire", "Labyrinthe de Prim", "Bruit de Perlin", "Fonction d'onde", "L-système", "Agrégation (DLA)", "Grammaire", "Bruit de Simplex", "Backtracking", "Diamond-Square"};
    return names[static_cast<int>(algorithm)];
}

const char* label(DungeonSize size)
{
    static const char* const names[] = {"Petit", "Moyen", "Grand"};
    return names[static_cast<int>(size)];
}

} // namespace dg
