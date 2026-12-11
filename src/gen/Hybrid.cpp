#include "gen/Steps.hpp"

#include "dg/algo/Path.hpp"

#include <algorithm>
#include <limits>
#include <numeric>
#include <tuple>

namespace dg {

namespace {

constexpr int Border = 5; // rock around the map, where corridors may run
constexpr int Block = 4;  // the parts are fitted together block by block, and lie at least one apart

// A part cropped to its floors.
struct Piece {
    const Dungeon* part = nullptr;
    Rect floors;
    std::vector<Point> blocks; // those with some floor
    Point size;                // in blocks
    Point place;               // in blocks
};

Piece pieceOf(const Dungeon& part)
{
    Piece out;
    out.part = &part;
    int x0 = part.width(), y0 = part.height(), x1 = 0, y1 = 0;
    for (int y = 0; y < part.height(); ++y)
        for (int x = 0; x < part.width(); ++x)
            if (part.isFloor(x, y))
                x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
    out.floors = {x0, y0, x1 - x0 + 1, y1 - y0 + 1};
    out.size = {(out.floors.w + Block - 1) / Block, (out.floors.h + Block - 1) / Block};
    for (int by = 0; by < out.size.y; ++by)
        for (int bx = 0; bx < out.size.x; ++bx) {
            bool floor = false;
            for (int y = 0; y < Block; ++y)
                for (int x = 0; x < Block; ++x)
                    floor = floor || part.isFloor(x0 + bx * Block + x, y0 + by * Block + y);
            if (floor)
                out.blocks.push_back({bx, by});
        }
    return out;
}

// Fits the pieces together, as tight as they go.
void fit(std::vector<Piece>& pieces, Rng& rng)
{
    rng.shuffle(pieces);
    std::stable_sort(pieces.begin(), pieces.end(), [](const Piece& a, const Piece& b) { return a.size.x * a.size.y > b.size.x * b.size.y; });

    // Large enough to line all of them up on any side of the first one.
    int reach = 2;
    for (const Piece& piece : pieces)
        reach += std::max(piece.size.x, piece.size.y) + 2;
    Grid<std::uint8_t> taken(2 * reach, 2 * reach);

    int x0 = reach, y0 = reach, x1 = reach, y1 = reach; // what is occupied so far
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        Piece& piece = pieces[i];
        piece.place = {reach, reach};
        if (i > 0) {
            // The smallest map, close to the proportions of the usual ones;
            // then as close as possible to its middle.
            auto best = std::tuple{std::numeric_limits<int>::max(), 0, 0};
            for (int y = y0 - piece.size.y - 1; y <= y1 + 1; ++y)
                for (int x = x0 - piece.size.x - 1; x <= x1 + 1; ++x) {
                    const int w = std::max(x1, x + piece.size.x) - std::min(x0, x), h = std::max(y1, y + piece.size.y) - std::min(y0, y);
                    const int dx = 2 * x + piece.size.x - x0 - x1, dy = 2 * y + piece.size.y - y0 - y1;
                    const auto score = std::tuple{std::max(w * 64, h * 92), w * h, dx * dx + dy * dy};
                    if (score < best && std::none_of(piece.blocks.begin(), piece.blocks.end(), [&](Point b) { return taken.at(x + b.x, y + b.y); })) {
                        best = score;
                        piece.place = {x, y};
                    }
                }
        }
        for (const Point b : piece.blocks)
            taken.fill(piece.place.x + b.x - 1, piece.place.y + b.y - 1, 3, 3, 1);
        const Point p = piece.place;
        x0 = i > 0 ? std::min(x0, p.x) : p.x, y0 = i > 0 ? std::min(y0, p.y) : p.y;
        x1 = std::max(x1, p.x + piece.size.x), y1 = std::max(y1, p.y + piece.size.y);
    }
}

} // namespace

void insertPart(Dungeon& d, const Dungeon& part, Point shift, bool keepIds)
{
    // Past every id in use or given before: plans number their own from 0.
    const auto first = [&](const auto& items, int next) {
        if (keepIds)
            return 0;
        for (const auto& item : items)
            next = std::max(next, item.id + 1);
        return next;
    };
    const int firstRoom = first(d.rooms, d.nextRoomId), firstCorridor = first(d.corridors, d.nextCorridorId), firstDoor = first(d.doors, d.nextDoorId);
    if (keepIds) {
        d.nextRoomId = std::max(d.nextRoomId, part.nextRoomId);
        d.nextCorridorId = std::max(d.nextCorridorId, part.nextCorridorId);
        d.nextDoorId = std::max(d.nextDoorId, part.nextDoorId);
    }
    const auto moved = [&](Point p) { return Point{p.x + shift.x, p.y + shift.y}; };

    for (int y = 0; y < part.height(); ++y)
        for (int x = 0; x < part.width(); ++x) {
            // The boxes may overlap: only the floors are its own.
            if (!part.isFloor(x, y))
                continue;
            const Point p = moved({x, y});
            d.cells[p] = part.cells[{x, y}];
            d.smoothness[p] = part.smoothness[{x, y}];
            d.water[p] = part.water[{x, y}];
            if (const int room = part.roomAt(x, y); room >= 0)
                d.roomIds[p] = static_cast<std::int16_t>(firstRoom + room);
        }
    for (Room room : part.rooms) {
        room.id += firstRoom;
        room.center = moved(room.center);
        room.bounds.x += shift.x, room.bounds.y += shift.y;
        for (Point& p : room.cells)
            p = moved(p);
        d.rooms.push_back(std::move(room));
    }
    for (std::size_t i = 0; i < part.corridors.size(); ++i) {
        Corridor corridor = part.corridors[i];
        if (!keepIds)
            corridor.id = firstCorridor + static_cast<int>(i);
        for (int* room : {&corridor.from, &corridor.to})
            if (*room >= 0)
                *room += firstRoom;
        for (Point& p : corridor.path)
            p = moved(p);
        d.corridors.push_back(std::move(corridor));
    }
    for (std::size_t i = 0; i < part.doors.size(); ++i) {
        Door door = part.doors[i];
        if (!keepIds)
            door.id = firstDoor + static_cast<int>(i);
        door.pos = moved(door.pos);
        d.doors.push_back(door);
    }
    const auto dx = static_cast<float>(shift.x), dy = static_cast<float>(shift.y);
    for (Prop prop : part.props) {
        prop.x += dx, prop.y += dy;
        d.props.push_back(prop);
    }
    for (Light light : part.lights) {
        light.x += dx, light.y += dy;
        d.lights.push_back(light);
    }
}

std::vector<int> assembleParts(Dungeon& d, const std::vector<Dungeon>& parts, Rng& rng)
{
    std::vector<Piece> pieces;
    for (const Dungeon& part : parts)
        pieces.push_back(pieceOf(part));
    fit(pieces, rng);

    int x0 = std::numeric_limits<int>::max(), y0 = x0, x1 = 0, y1 = 0;
    for (const Piece& piece : pieces) {
        x0 = std::min(x0, piece.place.x * Block), y0 = std::min(y0, piece.place.y * Block);
        x1 = std::max(x1, piece.place.x * Block + piece.floors.w), y1 = std::max(y1, piece.place.y * Block + piece.floors.h);
    }
    d.resize(x1 - x0 + 2 * Border, y1 - y0 + 2 * Border);

    std::vector<int> partOf;
    for (const Piece& piece : pieces) {
        insertPart(d, *piece.part, {piece.place.x * Block - x0 + Border - piece.floors.x, piece.place.y * Block - y0 + Border - piece.floors.y});
        partOf.resize(d.rooms.size(), static_cast<int>(piece.part - parts.data()));
    }
    return partOf;
}

void connectParts(Dungeon& d, const std::vector<Dungeon>& parts, const std::vector<int>& partOf, Rng& rng)
{
    const auto part = [&](int room) { return static_cast<std::size_t>(partOf[static_cast<std::size_t>(room)]); };
    const auto algorithm = [&](int room) { return parts[part(room)].seed.algorithm; };

    // The walls of the mazes are spared.
    Mask mazes(d.width(), d.height());
    const auto spare = [&](Point p) { mazes.fill(p.x - 2, p.y - 2, 5, 5, 1); };
    if (std::any_of(parts.begin(), parts.end(), [](const Dungeon& p) { return isMaze(p.seed.algorithm); })) {
        // Every floor which can be walked to from a room of a maze is in it.
        Mask seen(d.width(), d.height());
        for (const Room& room : d.rooms)
            if (isMaze(algorithm(room.id)) && !seen[room.center])
                for (const Point p : flood(d.width(), d.height(), room.center, [&](Point q) { return d.isFloor(q.x, q.y); }).order) {
                    seen[p] = 1;
                    spare(p);
                }
    }

    std::vector<Point> centers;
    for (const Room& room : d.rooms)
        centers.push_back(room.center);
    std::vector<Pair> pairs;
    for (const Pair& pair : pairsByDistance(centers))
        if (part(pair.link.a) != part(pair.link.b))
            pairs.push_back(pair);

    // The shortest way to have everything in one piece...
    std::vector<Link> links;
    Groups groups(static_cast<int>(parts.size()));
    for (const Pair& pair : pairs)
        if (groups.join(static_cast<int>(part(pair.link.a)), static_cast<int>(part(pair.link.b))))
            links.push_back(pair.link);
    // ...and a few other ways through, between other rooms.
    const std::size_t needed = links.size();
    for (const Pair& pair : pairs) {
        if (links.size() >= 3 * needed || pair.distance2 > 35 * 35)
            break;
        const auto [a, b] = pair.link;
        const bool used = std::any_of(links.begin(), links.end(), [&](const Link& l) { return l.a == a || l.b == a || l.a == b || l.b == b; });
        if (!used && rng.chance(50))
            links.push_back(pair.link);
    }

    for (const Link& link : links) {
        Room& from = d.rooms[static_cast<std::size_t>(link.a)];
        Room& to = d.rooms[static_cast<std::size_t>(link.b)];
        Corridor c;
        c.from = link.a, c.to = link.b;
        const auto wild = [&](const Room& room) { return isNatural(algorithm(room.id)) || room.shape == Shape::Cave; };
        const bool natural = wild(from) && wild(to);
        const int roll = rng.range(0, 99);
        c.width = roll < 35 ? 1 : roll < 75 ? 2 : 3;
        const bool winding = natural || rng.chance(25);
        c.path = findPath(d, from, to, winding, static_cast<std::uint32_t>(rng.next()), &mazes);
        carveCorridor(d, c, natural, &mazes);
        ++from.degree;
        ++to.degree;
        d.corridors.push_back(std::move(c));
    }
}

} // namespace dg
