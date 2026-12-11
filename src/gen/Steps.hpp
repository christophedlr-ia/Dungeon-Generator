#pragma once

#include "dg/algo/Graph.hpp"
#include "dg/algo/Mask.hpp"
#include "dg/core/Rng.hpp"
#include "gen/Dungeon.hpp"

#include <vector>

// Internal generation steps, in call order.
namespace dg {

// Usual size of a plan.
Point sizeOf(DungeonSize size);
Author author();
// All the rooms and corridors, by the algorithm of the seed.
void drawPlan(Dungeon& d, std::uint64_t hash);
// Copies a whole plan into a map, moved by `shift`. Its elements get fresh
// ids, unless they keep theirs: then the map must not have any yet.
void insertPart(Dungeon& d, const Dungeon& part, Point shift, bool keepIds = false);
// Only what is around the floors, with some rock.
Dungeon cropped(const Dungeon& plan);

// Digs a room out of these cells.
void addRoom(Dungeon& d, std::vector<Point> cells, Shape shape);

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
// The walls within `mazes` are opened no more than needed.
void carveCorridor(Dungeon& d, const Corridor& corridor, bool natural, const Mask* mazes = nullptr);
std::vector<Point> findPath(const Dungeon& d, const Room& from, const Room& to, bool winding, std::uint32_t noise, const Mask* mazes = nullptr);
void digCorridors(Dungeon& d, const std::vector<Link>& links, Rng& rng);
void placeDoors(Dungeon& d, Rng& rng);

// --- Hybrids: several algorithms in one dungeon ---
// Fits the plans together, whatever the size of the map it takes, and returns
// the part each room comes from.
std::vector<int> assembleParts(Dungeon& d, const std::vector<Dungeon>& parts, Rng& rng);
// Digs the corridors from one part to another.
void connectParts(Dungeon& d, const std::vector<Dungeon>& parts, const std::vector<int>& partOf, Rng& rng);

// The rooms of `themed` already have theirs, which they keep.
void assignRoles(Dungeon& d, Rng& rng, const std::vector<bool>& themed = {});
void furnish(Dungeon& d, Rng& rng);
std::string dungeonName(Algorithm algorithm, Rng& rng);

} // namespace dg
