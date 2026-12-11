#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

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

// Algorithms which can be told how many rooms to dig. Those of the others come
// out of a relief or of a puzzle.
constexpr bool choosesRooms(Algorithm algorithm)
{
    return algorithm == Algorithm::Aggregation
        || (!isNatural(algorithm) && algorithm != Algorithm::Wave && algorithm != Algorithm::DiamondSquare);
}

enum class DungeonSize { Small, Medium, Large };

// Everything the generator depends on. The textual code ("BM-K7RM2QXD") carries
// the algorithm and the size along with the seed, so that the code alone always
// rebuilds the very same dungeon.
//
// A hybrid mixes several algorithms, each with its own size: "M+BGCP-K7RM2QXD"
// is a medium dungeon, out of a large Partition and a small Cavern.
struct Seed {
    Algorithm algorithm = Algorithm::Partition;
    DungeonSize size = DungeonSize::Medium;
    std::string text;

    struct Part {
        Algorithm algorithm = Algorithm::Partition;
        DungeonSize size = DungeonSize::Medium;
        bool operator==(const Part&) const = default;
    };
    // Those of a hybrid, whose `algorithm` does not matter; in the order of the
    // algorithms, each of them at most once.
    std::vector<Part> parts = {};

    static constexpr std::size_t MaxTextLength = 21;
    static constexpr std::size_t MaxCodeLength = 3 + 2 * AlgorithmCount + MaxTextLength;

    bool hybrid() const { return !parts.empty(); }
    const Part* find(Algorithm algorithm) const;
    // Adds or changes a part.
    void setPart(Algorithm algorithm, DungeonSize size);
    void removePart(Algorithm algorithm);


    std::string code() const;
    std::uint64_t hash() const;

    // Accepts a full code, or a bare seed which keeps the current parameters.
    // An empty input gives an empty text.
    static Seed parse(std::string_view input, const Seed& current);
    // Non deterministic, readable text (no 0/O nor 1/I).
    static std::string randomText();
};

} // namespace dg
