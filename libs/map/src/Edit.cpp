#include "dg/map/Edit.hpp"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <map>
#include <optional>
#include <stdexcept>

namespace dg {

namespace {

bool contains(const Rect& r, Point p)
{
    return p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h;
}

// Cells of the room, its bounds and its centre: the floor cell closest to the
// middle.
void measure(Room& room, std::vector<Point> cells)
{
    Point first = cells.front(), last = first;
    long long sx = 0, sy = 0;
    for (const Point p : cells) {
        first = {std::min(first.x, p.x), std::min(first.y, p.y)};
        last = {std::max(last.x, p.x), std::max(last.y, p.y)};
        sx += p.x, sy += p.y;
    }
    room.bounds = {first.x, first.y, last.x - first.x + 1, last.y - first.y + 1};
    const auto n = static_cast<long long>(cells.size());
    const Point centroid{static_cast<int>(sx / n), static_cast<int>(sy / n)};
    room.center = *std::min_element(cells.begin(), cells.end(), [&](Point a, Point b) { return distance2(a, centroid) < distance2(b, centroid); });
    // A shape drawn by hand says what it looks like; the others keep theirs.
    if (room.shape == Shape::Rectangle || room.shape == Shape::Composite)
        room.shape = static_cast<int>(cells.size()) == room.bounds.w * room.bounds.h ? Shape::Rectangle : Shape::Composite;
    room.cells = std::move(cells);
}

} // namespace

// --- Changes ---------------------------------------------------------------------

Rect around(const Rect& a, const Rect& b)
{
    if (a.w <= 0 || a.h <= 0)
        return b;
    if (b.w <= 0 || b.h <= 0)
        return a;
    const int x = std::min(a.x, b.x), y = std::min(a.y, b.y);
    return {x, y, std::max(a.x + a.w, b.x + b.w) - x, std::max(a.y + a.h, b.y + b.h) - y};
}

void Changes::add(Point p)
{
    add(Rect{p.x, p.y, 1, 1});
}

void Changes::add(const Rect& r)
{
    cells = around(cells, r);
}

void Changes::add(const Changes& other)
{
    add(other.cells);
    rooms.insert(other.rooms.begin(), other.rooms.end());
    doors = doors || other.doors;
    corridors = corridors || other.corridors;
}

// --- Cells -----------------------------------------------------------------------

bool isWall(const Map& map, Point p)
{
    if (map.isFloor(p.x, p.y))
        return false;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (map.isFloor(p.x + dx, p.y + dy))
                return true;
    return false;
}

bool setFloor(Map& map, Point p, int room, std::uint8_t smoothness, Changes& changes)
{
    if (!map.inside(p.x, p.y))
        return false;
    const Cell cell = room >= 0 ? Cell::Room : Cell::Corridor;
    const int before = map.roomAt(p.x, p.y);
    const bool wasFloor = map.isFloor(p.x, p.y);
    if (map.cells[p] == cell && before == room)
        return false;
    if (room >= 0 && room > std::numeric_limits<std::int16_t>::max())
        throw std::out_of_range("too many rooms");
    map.cells[p] = cell;
    map.roomIds[p] = static_cast<std::int16_t>(room);
    if (!wasFloor) {
        map.smoothness[p] = smoothness;
        map.water[p] = 0;
    }
    if (before >= 0)
        changes.rooms.insert(before);
    if (room >= 0)
        changes.rooms.insert(room);
    changes.add(p);
    return true;
}

bool setRock(Map& map, Point p, Changes& changes)
{
    if (!map.isFloor(p.x, p.y))
        return false;
    if (const int before = map.roomAt(p.x, p.y); before >= 0)
        changes.rooms.insert(before);
    map.cells[p] = Cell::Rock;
    map.roomIds[p] = -1;
    map.water[p] = 0;
    map.smoothness[p] = 0;
    changes.add(p);
    return true;
}

bool setWater(Map& map, Point p, bool water, Changes& changes)
{
    if (!map.isFloor(p.x, p.y) || (map.water[p] != 0) == water)
        return false;
    map.water[p] = water;
    changes.add(p);
    return true;
}

bool setSmoothness(Map& map, Point p, std::uint8_t smoothness, Changes& changes)
{
    if (!map.isFloor(p.x, p.y) || map.smoothness[p] == smoothness)
        return false;
    map.smoothness[p] = smoothness;
    changes.add(p);
    return true;
}

std::optional<Point> floorBeside(const Map& map, Point wall)
{
    // Between a corridor and a room, it carries on the corridor: a passage
    // walled up then opened again is as it was.
    for (const Point d : Directions)
        if (map.inside(wall.x + d.x, wall.y + d.y) && map.at(wall.x + d.x, wall.y + d.y) == Cell::Corridor)
            return Point{wall.x + d.x, wall.y + d.y};
    for (const Point d : Directions)
        if (map.isFloor(wall.x + d.x, wall.y + d.y))
            return Point{wall.x + d.x, wall.y + d.y};
    for (const Point d : {Point{1, 1}, Point{-1, 1}, Point{-1, -1}, Point{1, -1}})
        if (map.isFloor(wall.x + d.x, wall.y + d.y))
            return Point{wall.x + d.x, wall.y + d.y};
    return std::nullopt;
}

bool removeWall(Map& map, Point wall, Changes& changes)
{
    if (!map.inside(wall.x, wall.y) || !isWall(map, wall))
        return false;
    const Point from = *floorBeside(map, wall);
    return setFloor(map, wall, map.roomAt(from.x, from.y), map.smoothness[from], changes);
}

std::vector<Point> openingAt(const Map& map, Point wall, int thickest)
{
    std::vector<Point> best;
    if (map.isFloor(wall.x, wall.y))
        return best;
    for (const Point d : Directions) {
        if (!map.isFloor(wall.x - d.x, wall.y - d.y))
            continue;
        std::vector<Point> way;
        Point p = wall;
        while (static_cast<int>(way.size()) < thickest && map.inside(p.x, p.y) && !map.isFloor(p.x, p.y)) {
            way.push_back(p);
            p = {p.x + d.x, p.y + d.y};
        }
        if (map.isFloor(p.x, p.y) && (best.empty() || way.size() < best.size()))
            best = std::move(way);
    }
    return best;
}

// --- Rooms and corridors ---------------------------------------------------------

int addRoom(Map& map, Role role, Shape shape)
{
    Room room;
    room.id = map.newRoomId();
    if (room.id > std::numeric_limits<std::int16_t>::max())
        throw std::out_of_range("too many rooms");
    room.role = role;
    room.shape = shape;
    map.rooms.push_back(std::move(room));
    return map.rooms.back().id;
}

int roomNear(const Map& map, Point p)
{
    if (const int room = map.roomAt(p.x, p.y); room >= 0)
        return room;
    for (const Point d : Directions)
        if (const int room = map.roomAt(p.x + d.x, p.y + d.y); room >= 0)
            return room;
    return -1;
}

int addCorridor(Map& map, std::vector<Point> path, int width, Changes& changes)
{
    if (path.empty())
        throw std::invalid_argument("a corridor needs a path");
    Corridor c;
    c.id = map.newCorridorId();
    c.width = std::max(1, width);
    c.from = roomNear(map, path.front());
    c.to = roomNear(map, path.back());
    c.path = std::move(path);
    map.corridors.push_back(std::move(c));
    changes.corridors = true;
    return map.corridors.back().id;
}

// --- Doors -----------------------------------------------------------------------

std::vector<Point> cellsOf(const Door& door)
{
    std::vector<Point> out;
    for (int i = 0; i < door.span; ++i)
        out.push_back(door.alongX ? Point{door.pos.x + i, door.pos.y} : Point{door.pos.x, door.pos.y + i});
    return out;
}

Rect boundsOf(const Door& door)
{
    return door.alongX ? Rect{door.pos.x, door.pos.y, door.span, 1} : Rect{door.pos.x, door.pos.y, 1, door.span};
}

const Door* doorAt(const Map& map, Point p)
{
    for (const Door& door : map.doors)
        if (contains(boundsOf(door), p))
            return &door;
    return nullptr;
}

Door fitDoor(const Map& map, Point p, bool iron, int widest)
{
    struct Fit {
        Door door;
        bool closed;  // walls at both ends
        bool passage; // floors on both sides
    };
    const auto fit = [&](bool alongX) {
        const Point side = alongX ? Point{1, 0} : Point{0, 1}, through{side.y, side.x};
        Point first = p;
        while (map.isFloor(first.x - side.x, first.y - side.y) && std::abs(first.x - p.x) + std::abs(first.y - p.y) < widest)
            first = {first.x - side.x, first.y - side.y};
        int span = 1;
        while (span < widest && map.isFloor(first.x + side.x * span, first.y + side.y * span))
            ++span;
        const Point last{first.x + side.x * (span - 1), first.y + side.y * (span - 1)};
        Fit out{{first, span, alongX, iron, 0}, false, true};
        out.closed = !map.isFloor(first.x - side.x, first.y - side.y) && !map.isFloor(last.x + side.x, last.y + side.y);
        for (const Point c : cellsOf(out.door))
            out.passage = out.passage && map.isFloor(c.x + through.x, c.y + through.y) && map.isFloor(c.x - through.x, c.y - through.y);
        return out;
    };
    const Fit a = fit(true), b = fit(false);
    const auto score = [](const Fit& f) { return (f.closed ? 0 : 100) + (f.passage ? 0 : 10) + f.door.span; };
    if (!a.closed && !b.closed)
        return {p, 1, true, iron, 0};
    return score(a) <= score(b) ? a.door : b.door;
}

int addDoor(Map& map, Door door, Changes& changes)
{
    door.id = map.newDoorId();
    door.span = std::max(1, door.span);
    map.doors.push_back(door);
    changes.doors = true;
    changes.add(boundsOf(door));
    return door.id;
}

bool removeDoor(Map& map, int id, Changes& changes)
{
    const auto it = std::find_if(map.doors.begin(), map.doors.end(), [&](const Door& d) { return d.id == id; });
    if (it == map.doors.end())
        return false;
    changes.doors = true;
    changes.add(boundsOf(*it));
    map.nextDoorId = std::max(map.nextDoorId, id + 1); // never given again
    map.doors.erase(it);
    return true;
}

bool changeDoor(Map& map, const Door& door, Changes& changes)
{
    Door* current = map.findDoor(door.id);
    if (!current)
        return false;
    Door next = door;
    next.span = std::max(1, next.span);
    if (current->pos == next.pos && current->span == next.span && current->alongX == next.alongX && current->iron == next.iron)
        return false;
    changes.doors = true;
    changes.add(boundsOf(*current));
    changes.add(boundsOf(next));
    *current = next;
    return true;
}

// --- Afterwards ------------------------------------------------------------------

namespace {

bool touching(Point a, Point b)
{
    return std::abs(a.x - b.x) + std::abs(a.y - b.y) == 1;
}

// The path of a corridor is the way it goes, from the middle of a room to the
// middle of the other: through rooms, and along the middle of a wide passage.
// The cells of it which have become rock leave it, and it falls into the
// pieces which still hold together. The piece with most corridor floor keeps
// the id; the others get new ones. Those which only lie within a room, or
// leave it to come straight back, go. An end which has been cut leads nowhere,
// unless it lies within a room. A corridor walled up, cut short or cut in two is
// thus still sound, and nothing reminds it of what it used to be.
bool cutCorridors(Map& map, const Rect& area)
{
    bool changed = false;
    std::vector<Corridor> pieces;
    for (const Corridor& c : map.corridors)
        map.nextCorridorId = std::max(map.nextCorridorId, c.id + 1); // in case it goes
    for (Corridor& c : map.corridors) {
        if (std::none_of(c.path.begin(), c.path.end(), [&](Point p) { return contains(area, p) && !map.isFloor(p.x, p.y); }))
            continue;
        changed = true;
        const Point first = c.path.front(), last = c.path.back();
        std::vector<std::vector<Point>> runs;
        for (std::size_t i = 0; i < c.path.size(); ++i) {
            const Point p = c.path[i];
            if (!map.isFloor(p.x, p.y))
                continue;
            if (runs.empty() || !touching(runs.back().back(), p) || !map.isFloor(c.path[i - 1].x, c.path[i - 1].y))
                runs.emplace_back();
            runs.back().push_back(p);
        }
        const auto corridorFloor = [&](const std::vector<Point>& run) {
            return std::count_if(run.begin(), run.end(), [&](Point p) { return map.at(p.x, p.y) == Cell::Corridor; });
        };
        std::erase_if(runs, [&](const std::vector<Point>& run) {
            const int room = map.roomAt(run.front().x, run.front().y);
            return corridorFloor(run) == 0 || (room >= 0 && map.roomAt(run.back().x, run.back().y) == room);
        });
        const auto main = std::max_element(runs.begin(), runs.end(), [&](const auto& a, const auto& b) { return corridorFloor(a) < corridorFloor(b); });
        const Corridor was = c;
        c.path.clear(); // goes, unless a piece is left
        for (auto run = runs.begin(); run != runs.end(); ++run) {
            Corridor piece = was;
            piece.cutFrom = was.lineage();
            piece.from = run->front() == first ? was.from : map.roomAt(run->front().x, run->front().y);
            piece.to = run->back() == last ? was.to : map.roomAt(run->back().x, run->back().y);
            piece.path = std::move(*run);
            if (run == main)
                c = std::move(piece);
            else
                pieces.push_back(std::move(piece));
        }
    }
    std::erase_if(map.corridors, [](const Corridor& c) { return c.path.empty(); });
    for (Corridor& piece : pieces) {
        piece.id = map.newCorridorId();
        map.corridors.push_back(std::move(piece));
    }
    return changed;
}

// The other way round: corridor floor given back within the area, which no
// corridor goes through, carries on a corridor whose end leads nowhere. It joins
// it to another such end, or to the room it reaches; a passage walled up then
// opened again is thus the same corridor as before. A corridor drawn by hand
// has its own path, and is never joined to another.
bool joinCorridors(Map& map, const Rect& area)
{
    bool changed = false;
    const auto inArea = [&](Point p) { return map.inside(p.x, p.y) && contains(area, p); };
    // Taken before any join: where corridors crossed, each one goes through again.
    Grid<std::uint8_t> taken(map.width(), map.height());
    for (const Corridor& c : map.corridors)
        for (const Point p : c.path)
            taken[p] = 1;
    for (bool again = true; again;) {
        again = false;
        const auto free = [&](Point p) { return inArea(p) && map.at(p.x, p.y) == Cell::Corridor && !taken[p]; };
        // The ends which lead nowhere, and where.
        struct End {
            std::size_t corridor;
            bool front;
        };
        std::vector<End> ends;
        for (std::size_t i = 0; i < map.corridors.size(); ++i) {
            const Corridor& c = map.corridors[i];
            if (c.from < 0)
                ends.push_back({i, true});
            if (c.to < 0 && (c.path.size() > 1 || c.from >= 0))
                ends.push_back({i, false});
        }
        const auto endPoint = [&](const End& e) {
            const Corridor& c = map.corridors[e.corridor];
            return e.front ? c.path.front() : c.path.back();
        };
        const auto roomBeside = [&](Point p) {
            for (const Point d : Directions)
                if (const int room = map.roomAt(p.x + d.x, p.y + d.y); room >= 0)
                    return room;
            return -1;
        };

        for (const End& end : ends) {
            const Point start = endPoint(end);
            // A room given back right at the end.
            int room = -1;
            for (const Point d : Directions)
                if (inArea({start.x + d.x, start.y + d.y}) && map.roomAt(start.x + d.x, start.y + d.y) >= 0)
                    room = map.roomAt(start.x + d.x, start.y + d.y);
            std::vector<Point> way;
            const End* other = nullptr;
            if (room < 0) {
                // The nearest way, through the free floor, to another end or a room.
                std::map<std::pair<int, int>, Point> cameFrom;
                std::vector<Point> queue;
                for (const Point d : Directions)
                    if (const Point n{start.x + d.x, start.y + d.y}; free(n)) {
                        cameFrom[{n.x, n.y}] = start;
                        queue.push_back(n);
                    }
                std::optional<Point> found;
                for (std::size_t i = 0; i < queue.size() && !found; ++i) {
                    const Point p = queue[i];
                    // Another piece of the same corridor first; then the end
                    // going straight on, where corridors crossed; then the
                    // room, where several came out of it; then any end.
                    const Point from = cameFrom[{p.x, p.y}], ahead{2 * p.x - from.x, 2 * p.y - from.y};
                    const int lineage = map.corridors[end.corridor].lineage();
                    const End *kin = nullptr, *straight = nullptr, *beside = nullptr;
                    for (const End& e : ends)
                        if (e.corridor != end.corridor && touching(endPoint(e), p)) {
                            if (map.corridors[e.corridor].lineage() == lineage)
                                kin = kin ? kin : &e;
                            else if (endPoint(e) == ahead)
                                straight = straight ? straight : &e;
                            else
                                beside = beside ? beside : &e;
                        }
                    other = kin ? kin : straight;
                    if (!other)
                        room = roomBeside(p);
                    if (!other && room < 0)
                        other = beside;
                    if (other || room >= 0) {
                        found = p;
                        break;
                    }
                    for (const Point d : Directions)
                        if (const Point n{p.x + d.x, p.y + d.y}; free(n) && !cameFrom.contains({n.x, n.y})) {
                            cameFrom[{n.x, n.y}] = p;
                            queue.push_back(n);
                        }
                }
                if (!found)
                    continue;
                for (Point p = *found; p != start; p = cameFrom[{p.x, p.y}])
                    way.push_back(p);
                std::reverse(way.begin(), way.end());
            }

            // The corridor, turned so that this end is its last cell.
            Corridor& c = map.corridors[end.corridor];
            if (end.front) {
                std::reverse(c.path.begin(), c.path.end());
                std::swap(c.from, c.to);
            }
            c.path.insert(c.path.end(), way.begin(), way.end());
            if (other) {
                Corridor& o = map.corridors[other->corridor];
                if (!other->front) {
                    std::reverse(o.path.begin(), o.path.end());
                    std::swap(o.from, o.to);
                }
                c.path.insert(c.path.end(), o.path.begin(), o.path.end());
                c.to = o.to;
                c.width = std::max(c.width, o.width);
                c.id = std::min(c.id, o.id); // the elder one; the other id is never given again
                c.cutFrom = c.lineage() == o.lineage() && c.lineage() != c.id ? c.cutFrom : -1;
                o.path.clear();
                std::erase_if(map.corridors, [](const Corridor& k) { return k.path.empty(); });
            } else {
                c.to = room;
            }
            changed = again = true;
            break; // the ends have changed
        }
    }
    return changed;
}

} // namespace

void tidy(Map& map, Changes& changes)
{
    if (!changes.rooms.empty()) {
        std::map<int, std::vector<Point>> cells;
        for (const int id : changes.rooms)
            cells[id];
        for (int y = 0; y < map.height(); ++y)
            for (int x = 0; x < map.width(); ++x)
                if (const auto it = cells.find(map.roomAt(x, y)); it != cells.end())
                    it->second.push_back({x, y});
        std::set<int> gone;
        for (auto& [id, points] : cells) {
            Room* room = map.findRoom(id);
            if (!room)
                continue;
            if (points.empty())
                gone.insert(id);
            else
                measure(*room, std::move(points));
        }
        if (!gone.empty()) {
            map.nextRoomId = std::max(map.nextRoomId, *gone.rbegin() + 1); // never given again
            std::erase_if(map.rooms, [&](const Room& r) { return gone.contains(r.id); });
            for (Corridor& c : map.corridors)
                for (int* end : {&c.from, &c.to})
                    if (gone.contains(*end))
                        *end = -1;
            changes.corridors = true;
        }
    }

    if (changes.cells.w > 0) {
        changes.corridors = cutCorridors(map, changes.cells) || changes.corridors;
        changes.corridors = joinCorridors(map, changes.cells) || changes.corridors;
        for (const Door& d : map.doors)
            map.nextDoorId = std::max(map.nextDoorId, d.id + 1);
        const auto buried = std::erase_if(map.doors, [&](const Door& d) {
            const std::vector<Point> cells = cellsOf(d);
            return std::none_of(cells.begin(), cells.end(), [&](Point p) { return map.isFloor(p.x, p.y); });
        });
        changes.doors = changes.doors || buried > 0;
    }

    if (changes.corridors) {
        for (Room& r : map.rooms)
            r.degree = 0;
        for (const Corridor& c : map.corridors)
            for (Room& r : map.rooms)
                r.degree += (r.id == c.from) + (r.id == c.to);
    }
}

Point growToHold(Map& map, const Rect& box, int margin)
{
    const int x0 = std::min(0, box.x - margin), y0 = std::min(0, box.y - margin);
    const int x1 = std::max(map.width(), box.x + box.w + margin), y1 = std::max(map.height(), box.y + box.h + margin);
    if (x0 == 0 && y0 == 0 && x1 == map.width() && y1 == map.height())
        return {0, 0};
    const Point shift{-x0, -y0};
    const auto moved = [&](Point p) { return Point{p.x + shift.x, p.y + shift.y}; };

    Grid<Cell> cells(x1 - x0, y1 - y0, Cell::Rock);
    Grid<std::int16_t> roomIds(x1 - x0, y1 - y0, -1);
    Grid<std::uint8_t> smoothness(x1 - x0, y1 - y0), water(x1 - x0, y1 - y0);
    for (int y = 0; y < map.height(); ++y)
        for (int x = 0; x < map.width(); ++x) {
            const Point p = moved({x, y});
            cells[p] = map.cells[{x, y}];
            roomIds[p] = map.roomIds[{x, y}];
            smoothness[p] = map.smoothness[{x, y}];
            water[p] = map.water[{x, y}];
        }
    map.cells = std::move(cells);
    map.roomIds = std::move(roomIds);
    map.smoothness = std::move(smoothness);
    map.water = std::move(water);

    for (Room& r : map.rooms) {
        for (Point& p : r.cells)
            p = moved(p);
        r.center = moved(r.center);
        r.bounds.x += shift.x, r.bounds.y += shift.y;
    }
    for (Corridor& c : map.corridors)
        for (Point& p : c.path)
            p = moved(p);
    for (Door& d : map.doors)
        d.pos = moved(d.pos);
    return shift;
}

} // namespace dg
