#include "gen/Wave.hpp"

#include "gen/Dungeon.hpp"

#include <algorithm>
#include <bit>
#include <bitset>
#include <stdexcept>
#include <utility>

namespace dg {

namespace {

using Options = std::bitset<256>; // tiles a slot may still become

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

class Wave {
public:
    Wave(int columns, int rows, const std::vector<Tile>& tiles)
        : m_columns(columns), m_rows(rows), m_tiles(tiles), m_slots(static_cast<std::size_t>(columns * rows))
    {
        if (tiles.size() > Options().size())
            throw std::logic_error("too many wave tiles");
        for (std::size_t t = 0; t < tiles.size(); ++t)
            for (std::size_t side = 0; side < 4; ++side)
                m_with[side][static_cast<std::size_t>(tiles[t].sides[side])].set(t);

        Options all;
        for (std::size_t t = 0; t < tiles.size(); ++t)
            all.set(t);
        for (int i = 0; i < columns * rows; ++i) {
            Options& slot = m_slots[static_cast<std::size_t>(i)] = all;
            for (std::size_t side = 0; side < 4; ++side)
                if (neighbour(i, side) < 0)
                    slot &= m_with[side][static_cast<std::size_t>(Socket::Wall)];
        }
        for (int i = 0; i < columns * rows; ++i)
            propagate(i);
    }

    bool run(Rng& rng)
    {
        struct Choice {
            std::vector<Options> before;
            int slot;
            std::size_t tile;
        };
        std::vector<Choice> history;
        int budget = 50 * m_columns * m_rows;
        for (int slot = leastOpen(rng); slot >= 0; slot = leastOpen(rng)) {
            const std::size_t tile = draw(slot, rng);
            history.push_back({m_slots, slot, tile});
            m_slots[static_cast<std::size_t>(slot)] = Options().set(tile);
            // On a contradiction, go back and rule out the tile just tried.
            for (bool ok = propagate(slot); !ok;) {
                if (history.empty() || --budget < 0)
                    return false;
                Choice last = std::move(history.back());
                history.pop_back();
                m_slots = std::move(last.before);
                Options& options = m_slots[static_cast<std::size_t>(last.slot)];
                options.reset(last.tile);
                ok = options.any() && propagate(last.slot);
            }
        }
        return true;
    }

    const Tile& at(std::size_t slot) const
    {
        std::size_t t = 0;
        while (!m_slots[slot][t])
            ++t;
        return m_tiles[t];
    }

private:
    int neighbour(int slot, std::size_t side) const
    {
        const int x = slot % m_columns + Directions[side].x, y = slot / m_columns + Directions[side].y;
        return x < 0 || y < 0 || x >= m_columns || y >= m_rows ? -1 : y * m_columns + x;
    }

    // Slot with the fewest options left, -1 once all are settled. Counting the
    // options stands for the entropy, whose logarithms are not portable.
    int leastOpen(Rng& rng) const
    {
        std::size_t fewest = Options().size() + 1;
        std::vector<int> ties;
        for (std::size_t i = 0; i < m_slots.size(); ++i) {
            const std::size_t count = m_slots[i].count();
            if (count < 2 || count > fewest)
                continue;
            if (count < fewest)
                ties.clear();
            fewest = count;
            ties.push_back(static_cast<int>(i));
        }
        return ties.empty() ? -1 : rng.pick(ties);
    }

    std::size_t draw(int slot, Rng& rng) const
    {
        const Options& options = m_slots[static_cast<std::size_t>(slot)];
        int total = 0;
        for (std::size_t t = 0; t < m_tiles.size(); ++t)
            total += options[t] ? m_tiles[t].weight : 0;
        int roll = rng.range(0, total - 1);
        std::size_t t = 0;
        while (!options[t] || (roll -= m_tiles[t].weight) >= 0)
            ++t;
        return t;
    }

    // Removes around the slot whatever no longer matches, and so on.
    bool propagate(int start)
    {
        std::vector<int> queue{start};
        while (!queue.empty()) {
            const int slot = queue.back();
            queue.pop_back();
            for (std::size_t side = 0; side < 4; ++side) {
                const int next = neighbour(slot, side);
                if (next < 0)
                    continue;
                Options allowed;
                for (std::size_t s = 0; s < SocketCount; ++s)
                    if ((m_slots[static_cast<std::size_t>(slot)] & m_with[side][s]).any())
                        allowed |= m_with[(side + 2) % 4][s];
                Options& options = m_slots[static_cast<std::size_t>(next)];
                const Options kept = options & allowed;
                if (kept.none())
                    return false;
                if (kept != options) {
                    options = kept;
                    queue.push_back(next);
                }
            }
        }
        return true;
    }

    int m_columns, m_rows;
    const std::vector<Tile>& m_tiles;
    std::vector<Options> m_slots;
    Options m_with[4][SocketCount]; // tiles having this socket on this side
};

} // namespace

std::vector<Tile> collapseWave(int columns, int rows, Rng& rng)
{
    static const std::vector<Tile> tiles = buildTiles();
    Wave wave(columns, rows, tiles);
    std::vector<Tile> out;
    if (wave.run(rng))
        for (std::size_t i = 0; i < static_cast<std::size_t>(columns * rows); ++i)
            out.push_back(wave.at(i));
    return out;
}

} // namespace dg
