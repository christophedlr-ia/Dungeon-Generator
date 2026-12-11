#include "gen/Seed.hpp"

#include "dg/core/Rng.hpp"

#include <algorithm>
#include <chrono>
#include <random>

namespace dg {

namespace {
constexpr std::string_view AlgorithmLetters = "BDCVRLNWSAGXTQ";
constexpr std::string_view SizeLetters = "PMG";
constexpr std::string_view Alphabet = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
} // namespace

std::string Seed::code() const
{
    std::string out;
    if (hybrid()) {
        out += SizeLetters[static_cast<std::size_t>(size)];
        out += '+';
        for (const Part& part : parts) {
            out += AlgorithmLetters[static_cast<std::size_t>(part.algorithm)];
            out += SizeLetters[static_cast<std::size_t>(part.size)];
        }
        return out + '-' + text;
    }
    out += AlgorithmLetters[static_cast<std::size_t>(algorithm)];
    out += SizeLetters[static_cast<std::size_t>(size)];
    return out + '-' + text;
}

std::uint64_t Seed::hash() const
{
    return hashText(code());
}

const Seed::Part* Seed::find(Algorithm wanted) const
{
    const auto it = std::find_if(parts.begin(), parts.end(), [&](const Part& p) { return p.algorithm == wanted; });
    return it == parts.end() ? nullptr : &*it;
}

void Seed::setPart(Algorithm wanted, DungeonSize newSize)
{
    removePart(wanted);
    parts.insert(std::find_if(parts.begin(), parts.end(), [&](const Part& p) { return p.algorithm > wanted; }), {wanted, newSize});
}

void Seed::removePart(Algorithm wanted)
{
    std::erase_if(parts, [&](const Part& p) { return p.algorithm == wanted; });
}

namespace {

// Reads "M+BGCP-"; returns the length of the prefix, 0 when it is not one.
std::size_t parseHybrid(std::string_view code, Seed& out)
{
    const auto dash = code.find('-');
    if (dash == std::string_view::npos || dash < 4 || dash % 2 != 0 || dash + 1 == code.size() || code[1] != '+')
        return 0;
    const auto size = SizeLetters.find(code[0]);
    if (size == std::string_view::npos)
        return 0;
    Seed found;
    for (std::size_t i = 2; i < dash; i += 2) {
        const auto a = AlgorithmLetters.find(code[i]), s = SizeLetters.find(code[i + 1]);
        if (a == std::string_view::npos || s == std::string_view::npos)
            return 0;
        found.setPart(static_cast<Algorithm>(a), static_cast<DungeonSize>(s));
    }
    out.size = static_cast<DungeonSize>(size);
    out.parts = std::move(found.parts);
    out.algorithm = out.parts.front().algorithm;
    return dash + 1;
}

} // namespace

Seed Seed::parse(std::string_view input, const Seed& current)
{
    std::string clean;
    for (char c : input) {
        if (c >= 'a' && c <= 'z')
            c = static_cast<char>(c - 'a' + 'A');
        if (c >= ' ' && c <= '~')
            clean += c;
    }
    const auto trim = [](std::string& s) {
        s.erase(0, s.find_first_not_of(' '));
        s.erase(s.find_last_not_of(' ') + 1);
    };
    trim(clean);

    Seed out = current;
    if (const std::size_t prefix = parseHybrid(clean, out)) {
        clean.erase(0, prefix);
        trim(clean);
    } else if (clean.size() > 3 && clean[2] == '-') {
        const auto a = AlgorithmLetters.find(clean[0]);
        const auto s = SizeLetters.find(clean[1]);
        if (a != std::string_view::npos && s != std::string_view::npos) {
            out.algorithm = static_cast<Algorithm>(a);
            out.size = static_cast<DungeonSize>(s);
            out.parts.clear();
            clean.erase(0, 3);
            trim(clean);
        }
    }
    // Keep code() within MaxCodeLength so that it can be typed back in full.
    out.text = clean.substr(0, MaxTextLength);
    trim(out.text);
    return out;
}

std::string Seed::randomText()
{
    std::random_device device;
    const auto now = static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    Rng rng((static_cast<std::uint64_t>(device()) << 32 | device()) ^ now);
    std::string out;
    for (int i = 0; i < 8; ++i)
        out += Alphabet[static_cast<std::size_t>(rng.range(0, static_cast<int>(Alphabet.size()) - 1))];
    return out;
}

} // namespace dg
