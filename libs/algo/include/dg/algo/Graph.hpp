#pragma once

#include "dg/core/Geometry.hpp"

#include <vector>

namespace dg {

// Edge between two points, by index.
struct Link {
    int a = 0, b = 0;
    bool operator==(const Link&) const = default;
};

// Prim's minimum spanning tree: the shortest links which connect every point.
std::vector<Link> spanningTree(const std::vector<Point>& points);

struct Pair {
    int distance2 = 0;
    Link link;
};
// All the pairs of points, closest first.
std::vector<Pair> pairsByDistance(const std::vector<Point>& points);

// What is connected to what (union-find).
class Groups {
public:
    explicit Groups(int count);
    // Whether they were apart until now.
    bool join(int a, int b);
    bool together(int a, int b) { return find(a) == find(b); }

private:
    std::vector<int> m_parent;
    int find(int i);
};

} // namespace dg
