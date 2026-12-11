#include "gen/Generator.hpp"

#include "gen/Steps.hpp"

#include <string>
#include <vector>

namespace dg {

namespace {

constexpr Point sizeOf(DungeonSize size)
{
    constexpr Point sizes[] = {{60, 42}, {92, 64}, {132, 92}};
    return sizes[static_cast<int>(size)];
}

// Rooms and corridors, by the algorithm of the seed.
void drawPlan(Dungeon& d, std::uint64_t hash)
{
    Rng layout(hash, "layout"), loops(hash, "loops"), corridors(hash, "corridors");

    std::vector<Link> links;
    switch (d.seed.algorithm) {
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
    if (isMaze(d.seed.algorithm) || d.seed.algorithm == Algorithm::Simplex)
        joinMaze(d);
}

// How much larger or smaller than usual the parts are, in percent: the global
// size pulls on them, without ever forcing them in.
int scaleOf(const Seed& seed)
{
    const auto area = [](DungeonSize size) { return sizeOf(size).x * sizeOf(size).y; };
    int total = 0;
    for (const Seed::Part& part : seed.parts)
        total += area(part.size);
    const int wanted = 10000 / total * area(seed.size) + 10000 % total * area(seed.size) / total;
    int percent = 80;
    while (percent < 120 && (percent + 1) * (percent + 1) <= wanted)
        ++percent;
    return percent;
}

// Same, for several algorithms at once. Returns the rooms which already have
// their roles.
std::vector<bool> drawHybrid(Dungeon& d, std::uint64_t hash)
{
    const int scale = scaleOf(d.seed);
    std::vector<Dungeon> parts;
    for (const Seed::Part& part : d.seed.parts) {
        Dungeon& plan = parts.emplace_back();
        plan.seed = {part.algorithm, part.size, d.seed.text};
        const Point size = sizeOf(part.size);
        plan.resize(size.x * scale / 100, size.y * scale / 100);
        drawPlan(plan, hashText(d.seed.code() + '/' + id(part.algorithm)));
    }
    Rng assembly(hash, "assembly"), junctions(hash, "junctions");
    const std::vector<int> partOf = assembleParts(d, parts, assembly);
    connectParts(d, parts, partOf, junctions);

    std::vector<bool> themed;
    for (const int part : partOf)
        themed.push_back(parts[static_cast<std::size_t>(part)].seed.algorithm == Algorithm::Grammar);
    return themed;
}

std::string algorithmIds(const Seed& seed)
{
    if (!seed.hybrid())
        return id(seed.algorithm);
    std::string out;
    for (const Seed::Part& part : seed.parts)
        out += (out.empty() ? "" : "+") + std::string(id(part.algorithm));
    return out;
}

} // namespace

Dungeon generate(const Seed& seed)
{
    const std::uint64_t hash = seed.hash();

    Dungeon d;
    d.seed = seed;
    d.author = {"Dungeon-Generator", DG_VERSION};
    d.origin = {seed.code(), algorithmIds(seed), id(seed.size), seed.text};

    std::vector<bool> themed;
    if (seed.hybrid()) {
        themed = drawHybrid(d, hash);
    } else {
        const Point size = sizeOf(seed.size);
        d.resize(size.x, size.y);
        drawPlan(d, hash);
    }

    Rng doors(hash, "doors"), roles(hash, "roles"), furniture(hash, "furniture"), name(hash, "name");
    placeDoors(d, doors);
    assignRoles(d, roles, themed);
    furnish(d, furniture);
    d.name = dungeonName(seed.hybrid() ? seed.parts.front().algorithm : seed.algorithm, name);
    for (std::size_t i = 0; i < d.corridors.size(); ++i)
        d.corridors[i].id = static_cast<int>(i);
    for (std::size_t i = 0; i < d.doors.size(); ++i)
        d.doors[i].id = static_cast<int>(i);
    return d;
}

} // namespace dg
