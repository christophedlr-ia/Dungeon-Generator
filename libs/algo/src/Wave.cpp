#include "dg/algo/Wave.hpp"

#include <algorithm>
#include <bitset>
#include <stdexcept>
#include <utility>

namespace dg {

namespace {

using Options = std::bitset<256>; // tiles a slot may still become

class Wave {
public:
    Wave(int columns, int rows, const std::vector<WaveTile>& tiles, std::optional<int> border)
        : m_columns(columns), m_rows(rows), m_tiles(tiles), m_slots(static_cast<std::size_t>(columns * rows))
    {
        int sockets = border.value_or(0) + 1;
        for (const WaveTile& tile : tiles)
            for (const int side : tile.sides)
                sockets = std::max(sockets, side + 1);
        for (auto& side : m_with)
            side.resize(static_cast<std::size_t>(sockets));
        for (std::size_t t = 0; t < tiles.size(); ++t)
            for (std::size_t side = 0; side < 4; ++side)
                m_with[side][static_cast<std::size_t>(tiles[t].sides[side])].set(t);

        Options all;
        for (std::size_t t = 0; t < tiles.size(); ++t)
            all.set(t);
        for (int i = 0; i < columns * rows; ++i) {
            Options& slot = m_slots[static_cast<std::size_t>(i)] = all;
            for (std::size_t side = 0; side < 4; ++side)
                if (border && neighbour(i, side) < 0)
                    slot &= m_with[side][static_cast<std::size_t>(*border)];
            m_possible = m_possible && slot.any();
        }
        for (int i = 0; i < columns * rows && m_possible; ++i)
            m_possible = propagate(i);
    }

    bool run(Rng& rng)
    {
        if (!m_possible)
            return false;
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

    std::size_t at(std::size_t slot) const
    {
        std::size_t t = 0;
        while (!m_slots[slot][t])
            ++t;
        return t;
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
                for (std::size_t s = 0; s < m_with[side].size(); ++s)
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
    const std::vector<WaveTile>& m_tiles;
    std::vector<Options> m_slots;
    std::array<std::vector<Options>, 4> m_with; // tiles having this number on this side
    bool m_possible = true;
};

} // namespace

std::vector<std::size_t> collapseWave(int columns, int rows, const std::vector<WaveTile>& tiles, std::optional<int> border, Rng& rng)
{
    const auto wrong = [](int side) { return side < 0 || side > 255; };
    if (tiles.empty() || tiles.size() > Options().size() || columns < 0 || rows < 0 || wrong(border.value_or(0))
        || std::any_of(tiles.begin(), tiles.end(), [&](const WaveTile& t) { return t.weight < 1 || std::any_of(t.sides.begin(), t.sides.end(), wrong); }))
        throw std::invalid_argument("wrong wave tiles");
    Wave wave(columns, rows, tiles, border);
    std::vector<std::size_t> out;
    if (wave.run(rng))
        for (std::size_t i = 0; i < static_cast<std::size_t>(columns * rows); ++i)
            out.push_back(wave.at(i));
    return out;
}

} // namespace dg
