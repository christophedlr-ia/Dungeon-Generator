#include "gen/Shapes.hpp"
#include "gen/Steps.hpp"
#include "gen/Wave.hpp"

#include <algorithm>
#include <limits>
#include <numeric>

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
    const auto offCenter = [&](Point p) {
        int score = distance2(p, centroid);
        // Ragged rooms are full of nooks: their centre must stand clear of the walls.
        if (shape == Shape::Ragged)
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx)
                    score += d.roomAt(p.x + dx, p.y + dy) == room.id ? 0 : 1000;
        return score;
    };
    room.center = *std::min_element(cells.begin(), cells.end(), [&](Point a, Point b) { return offCenter(a) < offCenter(b); });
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

// A few built rooms among the caves.
void buildChambers(Dungeon& d, Rng& rng)
{
    const int chambers = std::max(3, d.width * d.height / 1300);
    for (int tries = 0; tries < 200 && static_cast<int>(d.rooms.size()) < chambers; ++tries)
        tryRoom(d, randomBox(d, 6, 11, rng), 5, rng);
}

// Rock which can be dug without touching the rooms.
Mask freeRock(const Dungeon& d)
{
    Mask allowed(d.width, d.height);
    for (int y = Border; y < d.height - Border; ++y)
        for (int x = Border; x < d.width - Border; ++x) {
            bool ok = true;
            for (int dy = -2; dy <= 2 && ok; ++dy)
                for (int dx = -2; dx <= 2 && ok; ++dx)
                    ok = !d.isFloor(x + dx, y + dy);
            allowed.set(x, y, ok);
        }
    return allowed;
}

// Perlin gradient noise, about +-5000, with `period` cells between the lattice
// points. Integers only: floats could differ from one machine to another.
int perlin(int x, int y, int period, std::uint32_t seed)
{
    using Int = std::int64_t;
    static constexpr Point gradients[8] = {{10, 0}, {7, 7}, {0, 10}, {-7, 7}, {-10, 0}, {-7, -7}, {0, -10}, {7, -7}};
    constexpr Int One = 1024;
    const int lx = x / period, ly = y / period;
    const Int fx = (2 * (x % period) + 1) * One / (2 * period), fy = (2 * (y % period) + 1) * One / (2 * period);
    const auto corner = [&](int i, int j) -> Int {
        const Point g = gradients[hashCell(lx + i, ly + j, seed) % 8u];
        return g.x * (fx - i * One) + g.y * (fy - j * One);
    };
    const auto fade = [](Int t) { return t * t * t * (t * (6 * t - 15 * One) + 10 * One * One) / (One * One * One * One); };
    const auto lerp = [](Int a, Int b, Int t) { return a + (b - a) * t / One; };
    const Int u = fade(fx), v = fade(fy);
    return static_cast<int>(lerp(lerp(corner(0, 0), corner(1, 0), u), lerp(corner(0, 1), corner(1, 1), u), v));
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
    buildChambers(d, rng);
    const Mask allowed = freeRock(d);
    Mask noise(d.width, d.height);
    for (int y = Border; y < d.height - Border; ++y)
        for (int x = Border; x < d.width - Border; ++x)
            noise.set(x, y, allowed.at(x, y) && rng.chance(50));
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

void layoutRandomWalk(Dungeon& d, Rng& rng)
{
    const int area = d.width * d.height;
    const int wanted = area / 260;
    constexpr int Margin = Border + 2;
    const auto inMap = [&](Point p) { return p.x >= Margin && p.y >= Margin && p.x < d.width - Margin && p.y < d.height - Margin; };
    const auto clear = [&](Point p, int radius) {
        for (int y = p.y - radius; y <= p.y + radius; ++y)
            for (int x = p.x - radius; x <= p.x + radius; ++x)
                if (d.isFloor(x, y))
                    return false;
        return true;
    };

    // Drunkard's walk: short wanderings from the same point hollow out a room.
    const auto digRoom = [&](Point start) {
        Mask mask(d.width, d.height);
        mask.fill(start.x - 1, start.y - 1, 3, 3, true);
        std::vector<Point> cells{start};
        const int target = rng.range(26, 95);
        for (int walk = 0; walk < 60 && static_cast<int>(cells.size()) < target; ++walk) {
            Point p = start;
            for (int step = 0; step < 40; ++step) {
                const Point dir = Directions[rng.range(0, 3)];
                const Point n{p.x + dir.x, p.y + dir.y};
                if (!inMap(n) || !clear(n, 2))
                    continue;
                p = n;
                if (!mask.at(p.x, p.y)) {
                    mask.set(p.x, p.y, true);
                    cells.push_back(p);
                }
            }
        }
        // Remove the lone pillars and the thinnest walls.
        for (int pass = 0; pass < 2; ++pass) {
            const Mask old = mask;
            for (int y = Margin; y < d.height - Margin; ++y)
                for (int x = Margin; x < d.width - Margin; ++x) {
                    int floors = 0;
                    for (const Point dir : Directions)
                        floors += old.at(x + dir.x, y + dir.y);
                    if (floors >= 3 && clear({x, y}, 2))
                        mask.set(x, y, true);
                }
        }
        addRoom(d, components(mask).front(), Shape::Ragged);
    };

    digRoom({d.width / 2 + rng.range(-8, 8), d.height / 2 + rng.range(-6, 6)});
    int current = 0;
    for (int attempt = 0; attempt < 3000 && static_cast<int>(d.rooms.size()) < wanted; ++attempt) {
        // Stagger away from a room, with a vague sense of direction.
        std::vector<Point> path{rng.pick(d.rooms[static_cast<std::size_t>(current)].cells)};
        const int heading = rng.range(0, 3), length = rng.range(14, 36);
        for (int step = 0; step < length; ++step) {
            const int roll = rng.range(0, 99);
            const int turn = roll < 50 ? 0 : roll < 72 ? 1 : roll < 94 ? 3 : 2;
            const Point dir = Directions[(heading + turn) % 4];
            const Point n{path.back().x + dir.x, path.back().y + dir.y};
            if (inMap(n))
                path.push_back(n);
        }
        const bool found = clear(path.back(), 6);
        if (found) {
            const Point end = path.back();
            digRoom(end);
            Corridor c;
            c.from = current;
            c.to = static_cast<int>(d.rooms.size()) - 1;
            const int roll = rng.range(0, 99);
            c.width = roll < 45 ? 1 : roll < 80 ? 2 : 3;
            c.path = std::move(path);
            carveCorridor(d, c, false);
            ++d.rooms[static_cast<std::size_t>(c.from)].degree;
            ++d.rooms[static_cast<std::size_t>(c.to)].degree;
            d.corridors.push_back(std::move(c));
        }
        // Carry on from the new room, or start again from any other one.
        current = found && rng.chance(70) ? static_cast<int>(d.rooms.size()) - 1 : rng.range(0, static_cast<int>(d.rooms.size()) - 1);
    }
}

std::vector<Link> layoutPrimMaze(Dungeon& d, Rng& rng)
{
    const int usual = d.width * d.height / 330;
    const int wanted = usual + rng.range(-usual / 4, usual / 4);
    for (int tries = 0; tries < 1000 && static_cast<int>(d.rooms.size()) < wanted; ++tries)
        tryRoom(d, randomBox(d, 5, 10, rng), 5, rng);

    // The maze fills all the rock left, away from the room walls.
    const int width = d.mazeWidth = rng.chance(65) ? 1 : 2;
    const int step = width + 2;
    const int columns = (d.width - 2 * Border - width) / step + 1, rows = (d.height - 2 * Border - width) / step + 1;
    const auto cell = [&](Point node) { return Point{Border + node.x * step, Border + node.y * step}; };
    const auto open = [&](Point a, Point b) {
        const Point p = cell(a), q = cell(b);
        for (int y = std::min(p.y, q.y) - 2; y < std::max(p.y, q.y) + width + 2; ++y)
            for (int x = std::min(p.x, q.x) - 2; x < std::max(p.x, q.x) + width + 2; ++x)
                if (d.roomAt(x, y) >= 0)
                    return false;
        return true;
    };

    struct Passage {
        Point from, to;
    };
    Mask visited(columns, rows);
    for (int row = 0; row < rows; ++row)
        for (int column = 0; column < columns; ++column) {
            const Point start{column, row};
            if (visited.at(column, row) || !open(start, start))
                continue;
            // Randomised Prim: grow the maze through a random frontier passage.
            std::vector<Passage> frontier, maze;
            const auto visit = [&](Point node) {
                visited.set(node.x, node.y, true);
                for (const Point dir : Directions) {
                    const Point n{node.x + dir.x, node.y + dir.y};
                    if (n.x >= 0 && n.y >= 0 && n.x < columns && n.y < rows && !visited.at(n.x, n.y) && open(node, n))
                        frontier.push_back({node, n});
                }
            };
            visit(start);
            while (!frontier.empty()) {
                const auto pick = static_cast<std::size_t>(rng.range(0, static_cast<int>(frontier.size()) - 1));
                std::swap(frontier[pick], frontier.back());
                const Passage passage = frontier.back();
                frontier.pop_back();
                if (visited.at(passage.to.x, passage.to.y))
                    continue;
                maze.push_back(passage);
                visit(passage.to);
            }
            if (maze.size() < 5)
                continue; // a mere nook between two rooms
            for (const Passage& passage : maze) {
                const Point p = cell(passage.from), q = cell(passage.to);
                for (int y = std::min(p.y, q.y); y < std::max(p.y, q.y) + width; ++y)
                    for (int x = std::min(p.x, q.x); x < std::max(p.x, q.x) + width; ++x)
                        d.cells[d.index(x, y)] = Cell::Corridor;
            }
        }
    return spanningTree(d);
}

std::vector<Link> layoutPerlin(Dungeon& d, Rng& rng)
{
    const int area = d.width * d.height;
    const auto build = [&](int count, int margin) {
        const std::size_t wanted = d.rooms.size() + static_cast<std::size_t>(count);
        for (int tries = area / 8; tries > 0 && d.rooms.size() < wanted; --tries)
            tryRoom(d, randomBox(d, 5, 10, rng), margin, rng);
    };
    build(area / 480, 5);
    const Mask allowed = freeRock(d);

    // The noise is a relief: the hollows are caves, the deepest ones are lakes.
    const auto seed = static_cast<std::uint32_t>(rng.next());
    std::vector<int> depth(d.cells.size(), 0), sorted;
    for (int y = Border; y < d.height - Border; ++y)
        for (int x = Border; x < d.width - Border; ++x) {
            int value = perlin(x, y, 8, seed) + perlin(x, y, 4, seed + 1) / 3;
            // Rises towards the rim, so that no cave is cut straight.
            const int rim = std::min({x, y, d.width - 1 - x, d.height - 1 - y}) - Border;
            value -= std::max(0, 4 - rim) * 900;
            depth[d.index(x, y)] = value;
            sorted.push_back(value);
        }
    std::sort(sorted.begin(), sorted.end());
    const int shore = sorted[sorted.size() * 67 / 100], lake = sorted[sorted.size() * 84 / 100];

    Mask caves(d.width, d.height);
    for (int y = Border; y < d.height - Border; ++y)
        for (int x = Border; x < d.width - Border; ++x)
            caves.set(x, y, allowed.at(x, y) && depth[d.index(x, y)] > shore);
    for (auto& cave : components(caves)) {
        if (cave.size() < 18)
            continue;
        const bool flooded = rng.chance(75);
        for (const Point p : cave)
            d.water[d.index(p.x, p.y)] = flooded && depth[d.index(p.x, p.y)] > lake;
        addRoom(d, std::move(cave), Shape::Cave);
    }

    // Built rooms take the rock left between the caves.
    build(area / 300, 2);
    return spanningTree(d);
}

std::vector<Link> layoutWave(Dungeon& d, Rng& rng)
{
    constexpr int Side = 6; // cells along a tile
    const int columns = (d.width - 2 * Border) / Side, rows = (d.height - 2 * Border) / Side;
    const Point origin{(d.width - columns * Side) / 2, (d.height - rows * Side) / 2};

    struct Blob { // room tiles open onto each other
        std::vector<Point> tiles;
    };
    std::vector<Tile> tiles;
    std::vector<Blob> blobs;
    const auto tile = [&](Point p) -> const Tile& { return tiles[static_cast<std::size_t>(p.y * columns + p.x)]; };
    const auto findBlobs = [&] {
        blobs.clear();
        Mask seen(columns, rows);
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < columns; ++x) {
                if (!tile({x, y}).room || seen.at(x, y))
                    continue;
                Blob blob{{{x, y}}};
                seen.set(x, y, true);
                for (std::size_t i = 0; i < blob.tiles.size(); ++i)
                    for (std::size_t side = 0; side < 4; ++side) {
                        const Point p = blob.tiles[i], n{p.x + Directions[side].x, p.y + Directions[side].y};
                        if (tile(p).sides[side] == Socket::Open && !seen.at(n.x, n.y)) {
                            seen.set(n.x, n.y, true);
                            blob.tiles.push_back(n);
                        }
                    }
                blobs.push_back(std::move(blob));
            }
    };
    // Tiles only know their neighbours: draw again when the whole is poor, and
    // settle for the draw whose largest room is the least out of scale.
    const auto wanted = static_cast<std::size_t>(std::max(6, columns * rows / 12));
    std::vector<Tile> best;
    std::size_t smallest = std::numeric_limits<std::size_t>::max();
    for (int tries = 0; tries < 40 && smallest > 10; ++tries) {
        tiles = collapseWave(columns, rows, rng);
        if (tiles.empty())
            continue;
        findBlobs();
        if (blobs.size() < wanted)
            continue;
        const std::size_t largest = std::max_element(blobs.begin(), blobs.end(), [](const Blob& a, const Blob& b) { return a.tiles.size() < b.tiles.size(); })->tiles.size();
        if (largest < smallest) {
            smallest = largest;
            best = std::move(tiles);
        }
    }
    if (best.empty())
        return layoutScatter(d, rng);
    tiles = std::move(best);
    findBlobs();

    // Turn the tiles into cells.
    const auto corner = [&](Point p) { return Point{origin.x + p.x * Side, origin.y + p.y * Side}; };
    for (const Blob& blob : blobs) {
        const bool cut = rng.chance(35);
        std::vector<Point> cells;
        for (const Point p : blob.tiles) {
            const auto shut = [&](std::size_t side) { return tile(p).sides[side] != Socket::Open; };
            const int x0 = shut(2), y0 = shut(3), x1 = Side - 1 - shut(0), y1 = Side - 1 - shut(1);
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x) {
                    const bool atCorner = ((x == x0 && shut(2)) || (x == x1 && shut(0))) && ((y == y0 && shut(3)) || (y == y1 && shut(1)));
                    if (!cut || !atCorner)
                        cells.push_back({corner(p).x + x, corner(p).y + y});
                }
        }
        int x0 = columns, y0 = rows, x1 = 0, y1 = 0;
        for (const Point p : blob.tiles)
            x0 = std::min(x0, p.x), y0 = std::min(y0, p.y), x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
        const bool box = static_cast<int>(blob.tiles.size()) == (x1 - x0 + 1) * (y1 - y0 + 1);
        addRoom(d, std::move(cells), !box ? Shape::Composite : cut ? Shape::Octagon : Shape::Rectangle);
    }
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x)
            for (std::size_t side = 0; side < 4; ++side) {
                const int width = passageWidth(tile({x, y}).sides[side]);
                const Point dir = Directions[side], c = corner({x, y});
                // From the middle of the tile to its side.
                for (int along = 0; along < Side && width > 0; ++along)
                    for (int across = 3 - width / 2; across < 3 - width / 2 + width; ++across) {
                        const bool beyond = dir.x + dir.y > 0 ? along >= 3 - width / 2 : along < 3 - width / 2 + width;
                        const Point p{c.x + (dir.x != 0 ? along : across), c.y + (dir.x != 0 ? across : along)};
                        if (beyond && !d.isFloor(p.x, p.y))
                            d.cells[d.index(p.x, p.y)] = Cell::Corridor;
                    }
            }

    // Register what the passages connect, from one door to all the others.
    std::vector<int> group(d.rooms.size());
    std::iota(group.begin(), group.end(), 0);
    const auto join = [&](int a, int b) {
        const int from = group[static_cast<std::size_t>(a)], to = group[static_cast<std::size_t>(b)];
        std::replace(group.begin(), group.end(), from, to);
        return from != to;
    };
    Mask passages(d.width, d.height);
    for (int y = 0; y < d.height; ++y)
        for (int x = 0; x < d.width; ++x)
            passages.set(x, y, d.at(x, y) == Cell::Corridor);

    struct Opening {
        Point inside, outside;
        int room, width;
    };
    std::vector<Opening> doors;
    for (int y = 0; y < rows; ++y)
        for (int x = 0; x < columns; ++x)
            for (std::size_t side = 0; side < 4 && tile({x, y}).room; ++side)
                if (const int width = passageWidth(tile({x, y}).sides[side])) {
                    const Point c = corner({x, y}), dir = Directions[side];
                    Point out{c.x + 3, c.y + 3};
                    while (d.at(out.x, out.y) == Cell::Room)
                        out = {out.x + dir.x, out.y + dir.y};
                    const Point in{out.x - dir.x, out.y - dir.y};
                    doors.push_back({in, out, d.roomAt(in.x, in.y), width});
                }

    for (const auto& network : components(passages)) {
        Mask mask(d.width, d.height);
        for (const Point p : network)
            mask.set(p.x, p.y, true);
        std::vector<Opening> ends;
        for (const Opening& door : doors)
            if (mask.at(door.outside.x, door.outside.y))
                ends.push_back(door);
        if (ends.empty()) { // a ring which leads nowhere
            for (const Point p : network)
                d.cells[d.index(p.x, p.y)] = Cell::Rock;
            continue;
        }
        std::vector<int> parent(d.cells.size(), -1);
        std::vector<Point> queue{ends[0].outside};
        parent[d.index(queue[0].x, queue[0].y)] = static_cast<int>(d.index(queue[0].x, queue[0].y));
        for (std::size_t i = 0; i < queue.size(); ++i)
            for (const Point dir : Directions) {
                const Point n{queue[i].x + dir.x, queue[i].y + dir.y};
                if (mask.at(n.x, n.y) && parent[d.index(n.x, n.y)] < 0) {
                    parent[d.index(n.x, n.y)] = static_cast<int>(d.index(queue[i].x, queue[i].y));
                    queue.push_back(n);
                }
            }
        for (std::size_t i = 1; i < ends.size(); ++i) {
            Corridor c;
            c.from = ends[i].room;
            c.to = ends[0].room;
            c.width = ends[i].width;
            c.path.push_back(ends[i].inside);
            for (Point p = ends[i].outside; p != ends[0].outside;) {
                c.path.push_back(p);
                const int up = parent[d.index(p.x, p.y)];
                p = {up % d.width, up / d.width};
            }
            c.path.push_back(ends[0].outside);
            c.path.push_back(ends[0].inside);
            ++d.rooms[static_cast<std::size_t>(c.from)].degree;
            ++d.rooms[static_cast<std::size_t>(c.to)].degree;
            join(c.from, c.to);
            d.corridors.push_back(std::move(c));
        }
    }

    // Tiles do not ensure that all is connected: link the closest parts.
    struct Pair {
        int dist;
        Link link;
    };
    std::vector<Pair> pairs;
    const int count = static_cast<int>(d.rooms.size());
    for (int a = 0; a < count; ++a)
        for (int b = a + 1; b < count; ++b)
            pairs.push_back({distance2(d.rooms[static_cast<std::size_t>(a)].center, d.rooms[static_cast<std::size_t>(b)].center), {a, b}});
    std::stable_sort(pairs.begin(), pairs.end(), [](const Pair& l, const Pair& r) { return l.dist < r.dist; });
    std::vector<Link> links;
    for (const Pair& pair : pairs)
        if (join(pair.link.a, pair.link.b))
            links.push_back(pair.link);
    return links;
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
                [&](const Link& l) { return (l.a == a && l.b == b) || (l.a == b && l.b == a); })
                || std::any_of(d.corridors.begin(), d.corridors.end(),
                    [&](const Corridor& c) { return (c.from == a && c.to == b) || (c.from == b && c.to == a); });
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
