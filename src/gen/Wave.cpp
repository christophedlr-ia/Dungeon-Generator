#include "gen/Wave.hpp"

#include "dg/algo/Wave.hpp"

#include <algorithm>
#include <bit>

namespace dg {

namespace {

std::vector<Tile> buildTiles()
{
    constexpr Socket passages[] = {Socket::Narrow, Socket::Medium, Socket::Wide};
    std::vector<Tile> tiles;
    tiles.push_back({false, {}, 420}); // plain rock

    // Corridors never end nowhere: at least two sides are open.
    for (const Socket width : passages)
        for (unsigned mask = 0; mask < 16; ++mask) {
            const int count = std::popcount(mask);
            if (count < 2)
                continue;
            const bool straight = mask == 0b0101 || mask == 0b1010;
            Tile t;
            for (unsigned side = 0; side < 4; ++side)
                t.sides[side] = mask >> side & 1 ? width : Socket::Wall;
            t.weight = (straight ? 40 : count == 2 ? 16 : count == 3 ? 8 : 4) * (4 - passageWidth(width)) / 2;
            tiles.push_back(t);
            // A narrow passage may branch off a larger one.
            if (count == 3 && width != Socket::Narrow) {
                for (unsigned side = 0; side < 4; ++side)
                    if (!(mask >> ((side + 2) % 4) & 1))
                        t.sides[side] = Socket::Narrow;
                tiles.push_back(t);
            }
        }

    // Rooms spread over several tiles, through their open sides.
    for (unsigned mask = 0; mask < 16; ++mask) {
        const int open = std::popcount(mask);
        const bool through = mask == 0b0101 || mask == 0b1010;
        const int weight = open == 0 ? 24 : open == 1 ? 95 : through ? 12 : open == 2 ? 170 : open == 3 ? 52 : 16;
        Tile t;
        t.room = true;
        for (unsigned side = 0; side < 4; ++side)
            t.sides[side] = mask >> side & 1 ? Socket::Open : Socket::Wall;
        t.weight = weight;
        tiles.push_back(t);
        for (std::size_t a = 0; a < 4; ++a) {
            if (t.sides[a] == Socket::Open)
                continue;
            for (const Socket width : passages) {
                Tile door = t;
                door.sides[a] = width;
                door.weight = std::max(1, weight / (3 * passageWidth(width)));
                tiles.push_back(door);
            }
            for (std::size_t b = a + 1; b < 4; ++b) {
                if (t.sides[b] == Socket::Open)
                    continue;
                Tile doors = t;
                doors.sides[a] = doors.sides[b] = Socket::Narrow;
                doors.weight = std::max(1, weight / 4);
                tiles.push_back(doors);
            }
        }
    }
    return tiles;
}

} // namespace

std::vector<Tile> assembleTiles(int columns, int rows, Rng& rng)
{
    static const std::vector<Tile> tiles = buildTiles();
    static const std::vector<WaveTile> sides = [] {
        std::vector<WaveTile> out;
        for (const Tile& tile : tiles) {
            WaveTile& t = out.emplace_back();
            for (std::size_t side = 0; side < 4; ++side)
                t.sides[side] = static_cast<int>(tile.sides[side]);
            t.weight = tile.weight;
        }
        return out;
    }();
    std::vector<Tile> out;
    for (const std::size_t t : collapseWave(columns, rows, sides, static_cast<int>(Socket::Wall), rng))
        out.push_back(tiles[t]);
    return out;
}

} // namespace dg
