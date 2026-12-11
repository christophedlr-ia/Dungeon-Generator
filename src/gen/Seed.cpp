#include "gen/Seed.hpp"

#include "dg/core/Rng.hpp"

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
    out += AlgorithmLetters[static_cast<std::size_t>(algorithm)];
    out += SizeLetters[static_cast<std::size_t>(size)];
    return out + '-' + text;
}

std::uint64_t Seed::hash() const
{
    return hashText(code());
}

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
    if (clean.size() > 3 && clean[2] == '-') {
        const auto a = AlgorithmLetters.find(clean[0]);
        const auto s = SizeLetters.find(clean[1]);
        if (a != std::string_view::npos && s != std::string_view::npos) {
            out.algorithm = static_cast<Algorithm>(a);
            out.size = static_cast<DungeonSize>(s);
            clean.erase(0, 3);
            trim(clean);
        }
    }
    // Keep code() within MaxCodeLength so that it can be typed back in full.
    out.text = clean.substr(0, MaxCodeLength - 3);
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
