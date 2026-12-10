#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace dg {

enum class Algorithm { Partition, Scatter, Cavern, Voronoi, RandomWalk, PrimMaze, Perlin, Wave, LSystem, Aggregation, Grammar, Simplex, Backtracking, DiamondSquare };
constexpr int AlgorithmCount = 14;

// Algorithms whose dungeons are mostly made of caves.
constexpr bool isNatural(Algorithm algorithm)
{
    return algorithm == Algorithm::Cavern || algorithm == Algorithm::Perlin || algorithm == Algorithm::Aggregation
        || algorithm == Algorithm::Simplex;
}

// Algorithms whose corridors are the passages of a maze.
constexpr bool isMaze(Algorithm algorithm)
{
    return algorithm == Algorithm::PrimMaze || algorithm == Algorithm::Backtracking;
}

enum class DungeonSize { Small, Medium, Large };

// Everything the generator depends on. The textual code ("BM-K7RM2QXD") carries
// the algorithm and the size along with the seed, so that the code alone always
// rebuilds the very same dungeon.
struct Seed {
    Algorithm algorithm = Algorithm::Partition;
    DungeonSize size = DungeonSize::Medium;
    std::string text;

    static constexpr std::size_t MaxCodeLength = 24;

    std::string code() const;
    std::uint64_t hash() const;

    // Accepts a full code, or a bare seed which keeps the current parameters.
    // An empty input gives an empty text.
    static Seed parse(std::string_view input, const Seed& current);
    // Non deterministic, readable text (no 0/O nor 1/I).
    static std::string randomText();
};

} // namespace dg
