#include "gen/Generator.hpp"

#include "gen/Steps.hpp"

namespace dg {

Dungeon generate(const Seed& seed)
{
    const std::uint64_t hash = seed.hash();
    static constexpr Point sizes[] = {{60, 42}, {92, 64}, {132, 92}};

    Dungeon d;
    d.seed = seed;
    const Point size = sizes[static_cast<int>(seed.size)];
    d.width = size.x;
    d.height = size.y;
    const std::size_t count = static_cast<std::size_t>(d.width * d.height);
    d.cells.assign(count, Cell::Rock);
    d.roomIds.assign(count, -1);
    d.smoothness.assign(count, 0);
    d.water.assign(count, 0);

    Rng layout(hash, "layout"), loops(hash, "loops"), corridors(hash, "corridors"), doors(hash, "doors"),
        roles(hash, "roles"), furniture(hash, "furniture"), name(hash, "name");

    std::vector<Link> links;
    switch (seed.algorithm) {
    case Algorithm::Partition: links = layoutPartition(d, layout); break;
    case Algorithm::Scatter: links = layoutScatter(d, layout); break;
    case Algorithm::Cavern: links = layoutCavern(d, layout); break;
    case Algorithm::Voronoi: links = layoutVoronoi(d, layout); break;
    case Algorithm::RandomWalk: layoutRandomWalk(d, layout); break;
    case Algorithm::PrimMaze:
    case Algorithm::Backtracking: links = layoutMaze(d, layout); break;
    case Algorithm::Perlin: links = layoutPerlin(d, layout); break;
    case Algorithm::Wave: links = layoutWave(d, layout); break;
    case Algorithm::LSystem: layoutLSystem(d, layout); break;
    case Algorithm::Aggregation: layoutAggregation(d, layout); break;
    case Algorithm::Grammar: links = layoutGrammar(d, layout); break;
    case Algorithm::Simplex: links = layoutSimplex(d, layout); break;
    case Algorithm::DiamondSquare: links = layoutDiamondSquare(d, layout); break;
    }
    addLoops(d, links, loops);
    digCorridors(d, links, corridors);
    if (isMaze(seed.algorithm) || seed.algorithm == Algorithm::Simplex)
        joinMaze(d);
    placeDoors(d, doors);
    assignRoles(d, roles);
    furnish(d, furniture);
    d.name = dungeonName(seed.algorithm, name);
    return d;
}

} // namespace dg
