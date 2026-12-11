#include "dg/algo/Graph.hpp"

#include <algorithm>
#include <limits>
#include <numeric>

namespace dg {

std::vector<Link> spanningTree(const std::vector<Point>& points)
{
    std::vector<Link> links;
    const std::size_t n = points.size();
    if (n == 0)
        return links;
    std::vector<bool> done(n, false);
    std::vector<int> best(n, std::numeric_limits<int>::max());
    std::vector<std::size_t> parent(n, 0);
    done[0] = true;
    std::size_t last = 0;
    for (std::size_t step = 1; step < n; ++step) {
        std::size_t next = n;
        for (std::size_t i = 0; i < n; ++i) {
            if (done[i])
                continue;
            const int dist = distance2(points[i], points[last]);
            if (dist < best[i])
                best[i] = dist, parent[i] = last;
            if (next == n || best[i] < best[next])
                next = i;
        }
        done[next] = true;
        links.push_back({static_cast<int>(parent[next]), static_cast<int>(next)});
        last = next;
    }
    return links;
}

std::vector<Pair> pairsByDistance(const std::vector<Point>& points)
{
    std::vector<Pair> pairs;
    for (std::size_t a = 0; a < points.size(); ++a)
        for (std::size_t b = a + 1; b < points.size(); ++b)
            pairs.push_back({distance2(points[a], points[b]), {static_cast<int>(a), static_cast<int>(b)}});
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& l, const Pair& r) { return l.distance2 < r.distance2; });
    return pairs;
}

Groups::Groups(int count) : m_parent(static_cast<std::size_t>(count))
{
    std::iota(m_parent.begin(), m_parent.end(), 0);
}

int Groups::find(int i)
{
    while (m_parent[static_cast<std::size_t>(i)] != i) {
        int& parent = m_parent[static_cast<std::size_t>(i)];
        i = parent = m_parent[static_cast<std::size_t>(parent)];
    }
    return i;
}

bool Groups::join(int a, int b)
{
    const int from = find(a), to = find(b);
    m_parent[static_cast<std::size_t>(from)] = to;
    return from != to;
}

} // namespace dg
