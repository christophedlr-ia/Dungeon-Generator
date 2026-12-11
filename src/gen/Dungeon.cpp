#include "gen/Dungeon.hpp"

#include <iterator>

namespace dg {

const char* id(Algorithm algorithm)
{
    static const char* const ids[] = {"partition", "scatter", "cavern", "voronoi", "random-walk", "prim-maze", "perlin", "wave", "l-system",
        "aggregation", "grammar", "simplex", "backtracking", "diamond-square"};
    static_assert(std::size(ids) == AlgorithmCount);
    return ids[static_cast<int>(algorithm)];
}

const char* id(DungeonSize size)
{
    static const char* const ids[] = {"small", "medium", "large"};
    return ids[static_cast<int>(size)];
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
