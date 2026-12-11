// Rewriting systems and aggregation.
#include "dg/algo/Aggregation.hpp"
#include "dg/algo/Rewrite.hpp"

#include "check.hpp"

using namespace dg;

namespace {

void texts()
{
    Rng rng(4);
    std::string algae = "A"; // Lindenmayer's own example
    for (int i = 0; i < 5; ++i)
        CHECK(rewrite(algae, {{'A', {"AB"}}, {'B', {"A"}}}, rng));
    CHECK(algae == "ABAABABAABAAB");

    std::string done = "xyz";
    CHECK(!rewrite(done, {{'A', {"B"}}}, rng) && done == "xyz");

    // Every text gets its chance.
    std::string many(200, 'A');
    rewrite(many, {{'A', {"p", "q", "r"}}}, rng);
    CHECK(many.size() == 200 && many.find('p') != std::string::npos && many.find('q') != std::string::npos && many.find('r') != std::string::npos);
}

void clusters()
{
    Rng rng(6);
    std::size_t calls = 0;
    const auto cluster = aggregate(20, 15, 100, rng, [&](const Particle&) { ++calls; });
    CHECK(cluster.size() == 100 && calls == 100 && cluster[0].parent == -1 && cluster[0].node == Point{10, 7});
    Mask seen(20, 15);
    std::vector<bool> tip(100, true);
    for (std::size_t i = 0; i < cluster.size(); ++i) {
        CHECK(!seen.at(cluster[i].node.x, cluster[i].node.y));
        seen[cluster[i].node] = 1;
        if (i == 0)
            continue;
        const auto parent = static_cast<std::size_t>(cluster[i].parent);
        CHECK(parent < i && distance2(cluster[i].node, cluster[parent].node) == 1);
        tip[parent] = false;
    }
    for (std::size_t i = 0; i < cluster.size(); ++i)
        CHECK(cluster[i].tip == tip[i]);

    // More particles than cells, or none at all.
    CHECK(aggregate(4, 4, 1000, rng, [](const Particle&) {}).size() == 16);
    CHECK(aggregate(4, 4, 0, rng, [](const Particle&) {}).empty() && aggregate(0, 0, 5, rng, [](const Particle&) {}).empty());

    Mask mask(12, 12);
    growCluster(mask, 30, rng); // nothing to stick to
    CHECK(mask == Mask(12, 12));
    mask[{6, 6}] = 1;
    growCluster(mask, 40, rng);
    const auto parts = components(mask);
    CHECK(parts.size() == 1 && parts[0].size() > 15 && parts[0].size() <= 41);
}

} // namespace

int main()
{
    texts();
    clusters();
    return failures ? 1 : 0;
}
