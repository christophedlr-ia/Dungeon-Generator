#pragma once

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace dg {

// FNV-1a: stable on every platform, unlike std::hash.
constexpr std::uint64_t hashText(std::string_view text)
{
    std::uint64_t h = 14695981039346656037ull;
    for (const char c : text) {
        h ^= static_cast<std::uint8_t>(c);
        h *= 1099511628211ull;
    }
    return h;
}

constexpr std::uint32_t hashCell(int x, int y, std::uint32_t seed = 0)
{
    std::uint32_t h = seed ^ (static_cast<std::uint32_t>(x) * 374761393u) ^ (static_cast<std::uint32_t>(y) * 668265263u);
    h = (h ^ (h >> 13)) * 1274126177u;
    h = (h ^ (h >> 15)) * 2246822519u;
    return h ^ (h >> 16);
}

// SplitMix64. The standard distributions are implementation-defined, so every
// draw goes through the helpers below: one seed gives one dungeon everywhere.
// Never draw twice in the arguments of a call or the operands of an operator:
// compilers are free to choose which one comes first.
class Rng {
public:
    explicit constexpr Rng(std::uint64_t seed) : m_state(seed) {}
    // Independent stream: tuning one generation step leaves the others alone.
    constexpr Rng(std::uint64_t seed, std::string_view stream) : m_state(seed ^ hashText(stream)) {}

    constexpr std::uint64_t next()
    {
        m_state += 0x9E3779B97F4A7C15ull;
        std::uint64_t z = m_state;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }

    // Uniform integer in [lo, hi]; returns lo when the range is empty.
    constexpr int range(int lo, int hi)
    {
        if (hi <= lo)
            return lo;
        const auto span = static_cast<std::uint64_t>(hi - lo) + 1;
        return lo + static_cast<int>((next() >> 33) % span);
    }

    constexpr bool chance(int percent) { return range(0, 99) < percent; }
    constexpr float unit() { return static_cast<float>(next() >> 40) * (1.f / 16777216.f); }
    constexpr float real(float lo, float hi) { return lo + (hi - lo) * unit(); }

    template <typename T>
    const T& pick(const std::vector<T>& items)
    {
        return items[static_cast<std::size_t>(range(0, static_cast<int>(items.size()) - 1))];
    }

    template <typename T>
    void shuffle(std::vector<T>& items)
    {
        for (int i = static_cast<int>(items.size()) - 1; i > 0; --i)
            std::swap(items[static_cast<std::size_t>(i)], items[static_cast<std::size_t>(range(0, i))]);
    }

private:
    std::uint64_t m_state;
};

} // namespace dg
