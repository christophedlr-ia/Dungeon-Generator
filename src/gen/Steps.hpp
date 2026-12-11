#pragma once

#include "dg/core/Rng.hpp"
#include "gen/Dungeon.hpp"

#include <vector>

// Internal generation steps, in call order.
namespace dg {

struct Link {
    int a = 0, b = 0;
};

// Places the rooms and returns the links which connect all of them.
std::vector<Link> layoutPartition(Dungeon& d, Rng& rng);
std::vector<Link> layoutScatter(Dungeon& d, Rng& rng);
std::vector<Link> layoutCavern(Dungeon& d, Rng& rng);
std::vector<Link> layoutVoronoi(Dungeon& d, Rng& rng);
// Digs its own corridors: there is nothing left to link.
void layoutRandomWalk(Dungeon& d, Rng& rng);
// Prim or recursive backtracking, depending on the algorithm of the seed.
std::vector<Link> layoutMaze(Dungeon& d, Rng& rng);
std::vector<Link> layoutPerlin(Dungeon& d, Rng& rng);
// Digs its own corridors, and only links what they leave apart.
std::vector<Link> layoutWave(Dungeon& d, Rng& rng);
// Digs its own corridors, like the random walk.
void layoutLSystem(Dungeon& d, Rng& rng);
void layoutAggregation(Dungeon& d, Rng& rng);
// Gives the rooms their roles as well.
std::vector<Link> layoutGrammar(Dungeon& d, Rng& rng);
std::vector<Link> layoutSimplex(Dungeon& d, Rng& rng);
std::vector<Link> layoutDiamondSquare(Dungeon& d, Rng& rng);
// Opens the passages that no corridor has reached.
void joinMaze(Dungeon& d);

// Adds a few loops, so that the dungeon is not a plain tree.
void addLoops(const Dungeon& d, std::vector<Link>& links, Rng& rng);

// Digs along the path of the corridor, up to the room walls.
void carveCorridor(Dungeon& d, const Corridor& corridor, bool natural);
void digCorridors(Dungeon& d, const std::vector<Link>& links, Rng& rng);
void placeDoors(Dungeon& d, Rng& rng);
void assignRoles(Dungeon& d, Rng& rng);
void furnish(Dungeon& d, Rng& rng);
std::string dungeonName(Algorithm algorithm, Rng& rng);

} // namespace dg
