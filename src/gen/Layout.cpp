#include "gen/Shapes.hpp"
#include "gen/Steps.hpp"

#include <algorithm>
#include <limits>

namespace dg {

namespace {

constexpr int Border = 3; // rock kept around the map

int distance2(Point a, Point b)
{
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

void addRoom(Dungeon& d, std::vector<Point> cells, Shape shape)
{
    Room room;
    room.id = static_cast<int>(d.rooms.size());
    room.shape = shape;

    int x0 = d.width, y0 = d.height, x1 = 0, y1 = 0, sx = 0, sy = 0;
    for (const Point p : cells) {
        x0 = std::min(x0, p.x), y0 = std::min(y0, p.y), x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
        sx += p.x, sy += p.y;
        const auto i = d.index(p.x, p.y);
        d.cells[i] = Cell::Room;
        d.roomIds[i] = static_cast<std::int16_t>(room.id);
        if (shape == Shape::Cave)
            d.smoothness[i] = 2;
        else if (shape == Shape::Ellipse || shape == Shape::Ring || shape == Shape::Diamond || shape == Shape::Polygon || shape == Shape::Octagon)
            d.smoothness[i] = 1;
    }
    room.bounds = {x0, y0, x1 - x0 + 1, y1 - y0 + 1};
    const int n = static_cast<int>(cells.size());
    const Point centroid{sx / n, sy / n};
    room.center = *std::min_element(cells.begin(), cells.end(),
        [&](Point a, Point b) { return distance2(a, centroid) < distance2(b, centroid); });
    room.cells = std::move(cells);
    d.rooms.push_back(std::move(room));
}

// Tries to carve a room in the given box, keeping `margin` cells of rock around.
bool tryRoom(Dungeon& d, const Rect& box, int margin, Rng& rng)
{
    if (box.x < Border || box.y < Border || box.x + box.w > d.width - Border || box.y + box.h > d.height - Border)
        return false;
    for (int y = box.y - margin; y < box.y + box.h + margin; ++y)
        for (int x = box.x - margin; x < box.x + box.w + margin; ++x)
            if (d.isFloor(x, y))
                return false;

    Shape shape = randomShape(box.w, box.h, rng);
    const Mask mask = buildShape(shape, box.w, box.h, rng);
    std::vector<Point> cells;
    for (int y = 0; y < mask.h; ++y)
        for (int x = 0; x < mask.w; ++x)
            if (mask.at(x, y))
                cells.push_back({box.x + x, box.y + y});
    addRoom(d, std::move(cells), shape);
    return true;
}

// Random box anywhere on the map; sizes favour medium rooms.
Rect randomBox(const Dungeon& d, int lo, int hi, Rng& rng)
{
    const int w = (rng.range(lo, hi) + rng.range(lo, hi)) / 2 + rng.range(0, 2);
    const int h = std::max(lo, (rng.range(lo, hi) + rng.range(lo, hi)) / 2 - rng.range(0, 1));
    return {rng.range(Border, d.width - Border - w), rng.range(Border, d.height - Border - h), w, h};
}

// Prim's minimum spanning tree over the room centres.
std::vector<Link> spanningTree(const Dungeon& d)
{
    std::vector<Link> links;
    const int n = static_cast<int>(d.rooms.size());
    if (n == 0)
        return links;
    const auto room = [&](int i) -> const Room& { return d.rooms[static_cast<std::size_t>(i)]; };
    std::vector<bool> done(static_cast<std::size_t>(n), false);
    std::vector<int> best(static_cast<std::size_t>(n), std::numeric_limits<int>::max()), parent(static_cast<std::size_t>(n), 0);
    done[0] = true;
    int last = 0;
    for (int step = 1; step < n; ++step) {
        int next = -1;
        for (int i = 0; i < n; ++i) {
            const auto u = static_cast<std::size_t>(i);
            if (done[u])
                continue;
            const int dist = distance2(room(i).center, room(last).center);
            if (dist < best[u])
                best[u] = dist, parent[u] = last;
            if (next < 0 || best[u] < best[static_cast<std::size_t>(next)])
                next = i;
        }
        done[static_cast<std::size_t>(next)] = true;
        links.push_back({parent[static_cast<std::size_t>(next)], next});
        last = next;
    }
    return links;
}

// Splits the area, digs rooms in the leaves and links both halves on the way
// back up. Returns the rooms found below this node.
std::vector<int> partition(Dungeon& d, const Rect& area, std::vector<Link>& links, Rng& rng)
{
    constexpr int MinLeaf = 11;
    const bool canX = area.w >= 2 * MinLeaf, canY = area.h >= 2 * MinLeaf;
    const bool small = area.w <= 22 && area.h <= 20;

    if ((!canX && !canY) || (small && rng.chance(45))) {
        const int maxW = area.w - 3, maxH = area.h - 3;
        const int w = rng.range(std::max(5, maxW * 55 / 100), maxW), h = rng.range(std::max(5, maxH * 55 / 100), maxH);
        const Rect box{area.x + rng.range(0, maxW - w), area.y + rng.range(0, maxH - h), w, h};
        if (rng.chance(7) || !tryRoom(d, box, 2, rng))
            return {};
        return {static_cast<int>(d.rooms.size()) - 1};
    }

    const bool splitX = canX && (!canY || area.w * 10 > area.h * 12 || (area.h * 10 <= area.w * 12 && rng.chance(50)));
    Rect first = area, second = area;
    if (splitX) {
        first.w = std::clamp(area.w * rng.range(36, 64) / 100, MinLeaf, area.w - MinLeaf);
        second.x += first.w, second.w -= first.w;
    } else {
        first.h = std::clamp(area.h * rng.range(36, 64) / 100, MinLeaf, area.h - MinLeaf);
        second.y += first.h, second.h -= first.h;
    }
    std::vector<int> a = partition(d, first, links, rng);
    const std::vector<int> b = partition(d, second, links, rng);

    Link closest;
    int best = std::numeric_limits<int>::max();
    for (const int i : a)
        for (const int j : b) {
            const int dist = distance2(d.rooms[static_cast<std::size_t>(i)].center, d.rooms[static_cast<std::size_t>(j)].center);
            if (dist < best)
                best = dist, closest = {i, j};
        }
    if (!a.empty() && !b.empty())
        links.push_back(closest);
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

} // namespace

std::vector<Link> layoutPartition(Dungeon& d, Rng& rng)
{
    std::vector<Link> links;
    // The +3 compensates for the rock each leaf keeps on its right and bottom.
    partition(d, {Border, Border, d.width - 2 * Border + 3, d.height - 2 * Border + 3}, links, rng);
    return links;
}

std::vector<Link> layoutScatter(Dungeon& d, Rng& rng)
{
    // Large rooms first: they would not fit later on.
    const int area = d.width * d.height;
    for (int i = area / 60; i > 0; --i)
        tryRoom(d, randomBox(d, 11, 17, rng), 3, rng);
    const std::size_t limit = d.rooms.size() / 2 + 2;
    while (d.rooms.size() > limit) { // keep only some of them
        for (const Point p : d.rooms.back().cells) {
            const auto i = d.index(p.x, p.y);
            d.cells[i] = Cell::Rock;
            d.roomIds[i] = -1;
            d.smoothness[i] = 0;
        }
        d.rooms.pop_back();
    }
    for (int i = area / 20; i > 0; --i)
        tryRoom(d, randomBox(d, 5, 11, rng), rng.range(2, 4), rng);
    return spanningTree(d);
}

std::vector<Link> layoutCavern(Dungeon& d, Rng& rng)
{
    // A few built chambers, then natural caves everywhere else.
    const int area = d.width * d.height;
    const int chambers = std::max(3, area / 1300);
    for (int tries = 0; tries < 200 && static_cast<int>(d.rooms.size()) < chambers; ++tries)
        tryRoom(d, randomBox(d, 6, 11, rng), 5, rng);

    Mask noise(d.width, d.height), allowed(d.width, d.height);
    for (int y = Border; y < d.height - Border; ++y) {
        for (int x = Border; x < d.width - Border; ++x) {
            bool ok = true;
            for (int dy = -2; dy <= 2 && ok; ++dy)
                for (int dx = -2; dx <= 2 && ok; ++dx)
                    ok = !d.isFloor(x + dx, y + dy);
            allowed.set(x, y, ok);
            noise.set(x, y, ok && rng.chance(50));
        }
    }
    for (int i = 0; i < 5; ++i) {
        smoothCave(noise);
        for (std::size_t c = 0; c < noise.cells.size(); ++c)
            noise.cells[c] = noise.cells[c] && allowed.cells[c];
    }
    for (auto& cave : components(noise))
        if (cave.size() >= 26)
            addRoom(d, std::move(cave), Shape::Cave);
    return spanningTree(d);
}

std::vector<Link> layoutVoronoi(Dungeon& d, Rng& rng)
{
    const Rect area{Border, Border, d.width - 2 * Border, d.height - 2 * Border};
    std::vector<Point> sites(static_cast<std::size_t>(area.w * area.h / 130));
    for (Point& s : sites)
        s = {rng.range(area.x, area.x + area.w - 1), rng.range(area.y, area.y + area.h - 1)};

    // Every cell belongs to its closest site.
    std::vector<int> owner(d.cells.size(), -1);
    const auto assign = [&] {
        for (int y = area.y; y < area.y + area.h; ++y)
            for (int x = area.x; x < area.x + area.w; ++x) {
                const auto closest = std::min_element(sites.begin(), sites.end(),
                    [&](Point a, Point b) { return distance2(a, {x, y}) < distance2(b, {x, y}); });
                owner[d.index(x, y)] = static_cast<int>(closest - sites.begin());
            }
    };
    assign();

    // One Lloyd relaxation: evens out the regions, yet leaves them irregular.
    std::vector<Point> sum(sites.size());
    std::vector<int> count(sites.size(), 0);
    for (int y = area.y; y < area.y + area.h; ++y)
        for (int x = area.x; x < area.x + area.w; ++x) {
            const auto o = static_cast<std::size_t>(owner[d.index(x, y)]);
            sum[o].x += x, sum[o].y += y, ++count[o];
        }
    for (std::size_t i = 0; i < sites.size(); ++i)
        if (count[i] > 0)
            sites[i] = {sum[i].x / count[i], sum[i].y / count[i]};
    assign();

    // Each region becomes a room once its sides are pushed back into walls.
    for (int site = 0; site < static_cast<int>(sites.size()); ++site) {
        const int wall = rng.chance(80) ? 1 : 2;
        bool edge = false;
        Mask mask(d.width, d.height);
        for (int y = area.y; y < area.y + area.h; ++y)
            for (int x = area.x; x < area.x + area.w; ++x) {
                if (owner[d.index(x, y)] != site)
                    continue;
                bool inner = true;
                for (int dy = -wall; dy <= wall; ++dy)
                    for (int dx = -wall; dx <= wall; ++dx) {
                        const int o = owner[d.index(x + dx, y + dy)];
                        edge = edge || o < 0;
                        inner = inner && o == site;
                    }
                mask.set(x, y, inner);
            }
        // Empty regions, mostly on the rim, break up the outline of the map.
        if (rng.chance(edge ? 20 : 6))
            continue;
        auto parts = components(mask);
        const auto largest = std::max_element(parts.begin(), parts.end(), [](const auto& a, const auto& b) { return a.size() < b.size(); });
        if (largest != parts.end() && largest->size() >= 20)
            addRoom(d, std::move(*largest), Shape::Polygon);
    }
    return spanningTree(d);
}

void addLoops(const Dungeon& d, std::vector<Link>& links, Rng& rng)
{
    const int n = static_cast<int>(d.rooms.size());
    struct Candidate {
        int dist;
        Link link;
    };
    std::vector<Candidate> candidates;
    for (int a = 0; a < n; ++a)
        for (int b = a + 1; b < n; ++b) {
            const bool known = std::any_of(links.begin(), links.end(),
                [&](const Link& l) { return (l.a == a && l.b == b) || (l.a == b && l.b == a); });
            if (!known)
                candidates.push_back({distance2(d.rooms[static_cast<std::size_t>(a)].center, d.rooms[static_cast<std::size_t>(b)].center), {a, b}});
        }
    std::stable_sort(candidates.begin(), candidates.end(), [](const auto& l, const auto& r) { return l.dist < r.dist; });

    int wanted = std::max(1, n / 5);
    for (const Candidate& c : candidates) {
        if (wanted == 0 || c.dist > 30 * 30)
            break;
        if (rng.chance(30)) {
            links.push_back(c.link);
            --wanted;
        }
    }
}

} // namespace dg
