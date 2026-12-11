#include "gen/Edit.hpp"

#include "gen/Portion.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <set>
#include <utility>

namespace dg {

namespace {

bool contains(const Rect& r, Point p)
{
    return p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h;
}

Rect boxOf(const std::vector<Point>& cells)
{
    Rect out;
    for (const Point p : cells)
        out = around(out, {p.x, p.y, 1, 1});
    return out;
}

bool nearFloor(const Map& m, int x, int y)
{
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (m.isFloor(x + dx, y + dy))
                return true;
    return false;
}

std::uint8_t smoothnessOf(Tool tool)
{
    return tool == Tool::Natural ? 2 : tool == Tool::Rounded ? 1 : 0;
}

// Of the floor which new cells join: they look the same.
std::uint8_t smoothnessNear(const Map& m, Point p)
{
    if (m.isFloor(p.x, p.y))
        return m.smoothness[p];
    if (const std::optional<Point> floor = floorBeside(m, p))
        return m.smoothness[*floor];
    return 0;
}

std::uint8_t smoothnessOfRoom(const Map& m, int room)
{
    const Room* r = m.findRoom(room);
    return r && !r->cells.empty() ? m.smoothness[r->center] : 0;
}

// The first room which the cells touch, -1 when none.
int roomTouched(const Map& m, const std::vector<Point>& cells)
{
    for (const Point p : cells)
        if (const int room = roomNear(m, p); room >= 0)
            return room;
    return -1;
}

// Where an opening leads, and how the dug cells should be: part of the room on
// both sides, or else a passage.
struct Way {
    std::vector<Point> cells;
    int room = -1;
    std::uint8_t smoothness = 0;
};

Way wayThrough(const Map& m, Point wall)
{
    Way out{openingAt(m, wall), -1, 0};
    if (out.cells.empty())
        return out;
    const Point first = out.cells.front(), last = out.cells.back();
    Point dir{0, 0};
    for (const Point d : Directions)
        if (m.isFloor(first.x - d.x, first.y - d.y) && m.isFloor(last.x + d.x, last.y + d.y)
            && (out.cells.size() == 1 || Point{out.cells[1].x - first.x, out.cells[1].y - first.y} == d)) {
            dir = d;
            break;
        }
    const Point before{first.x - dir.x, first.y - dir.y}, after{last.x + dir.x, last.y + dir.y};
    const int a = m.roomAt(before.x, before.y), b = m.roomAt(after.x, after.y);
    out.room = a >= 0 && a == b ? a : -1;
    out.smoothness = m.smoothness[before];
    return out;
}

bool makesFloors(Tool tool)
{
    return tool == Tool::RoomFloor || tool == Tool::CorridorFloor || tool == Tool::RemoveWall || tool == Tool::Opening;
}

// The furniture is a preview only: what stands in the rock goes, as do the
// torches and banners whose wall has gone, with their lights.
void tidyDecor(Dungeon& d, Rect area)
{
    area = {area.x - 2, area.y - 2, area.w + 4, area.h + 4};
    const auto cellOf = [](float x, float y) { return Point{static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y))}; };
    std::vector<std::pair<float, float>> gone;
    std::erase_if(d.props, [&](const Prop& p) {
        const Point c = cellOf(p.x, p.y);
        if (!contains(area, c))
            return false;
        const bool hanging = p.kind == PropKind::Torch || p.kind == PropKind::Banner;
        const bool out = hanging ? d.isFloor(c.x, c.y) || !nearFloor(d, c.x, c.y) : !d.isFloor(c.x, c.y);
        if (out)
            gone.emplace_back(p.x, p.y);
        return out;
    });
    std::erase_if(d.lights, [&](const Light& l) {
        const Point c = cellOf(l.x, l.y);
        if (!contains(area, c))
            return false;
        for (const auto& [x, y] : gone)
            if (std::abs(l.x - x) < 0.3f && std::abs(l.y - y) < 0.4f)
                return true;
        return !d.isFloor(c.x, c.y) && !nearFloor(d, c.x, c.y);
    });
}

// The map after it has grown for these floors, in its current coordinates.
Rect grownBounds(const Map& m, const Rect& floors)
{
    const Rect map{0, 0, m.width(), m.height()};
    if (floors.w == 0 || (floors.x >= EditMargin && floors.y >= EditMargin && floors.x + floors.w <= m.width() - EditMargin && floors.y + floors.h <= m.height() - EditMargin))
        return map;
    return around(map, {floors.x - EditGrowth, floors.y - EditGrowth, floors.w + 2 * EditGrowth, floors.h + 2 * EditGrowth});
}

void growFor(Dungeon& d, const Rect& floors, EditResult& out)
{
    const Rect bounds = grownBounds(d, floors);
    if (bounds == Rect{0, 0, d.width(), d.height()})
        return;
    out.shift = growDungeon(d, bounds, 0);
    out.grown = true;
    out.changes.add(Rect{0, 0, d.width(), d.height()});
}

Point moved(Point p, Point shift)
{
    return {p.x + shift.x, p.y + shift.y};
}

} // namespace

// --- Plans -----------------------------------------------------------------------

Plan plan(const Map& m, const Stroke& stroke)
{
    Plan out;
    const auto take = [&](Point p) { out.cells.push_back(p); };
    switch (stroke.tool) {
    case Tool::RoomFloor:
        out.room = roomTouched(m, stroke.cells);
        for (const Point p : stroke.cells)
            if (m.at(p.x, p.y) != Cell::Room || m.roomAt(p.x, p.y) != out.room)
                take(p);
        break;
    case Tool::CorridorFloor:
        for (const Point p : stroke.cells)
            if (m.at(p.x, p.y) != Cell::Corridor)
                take(p);
        break;
    case Tool::EraseFloor:
    case Tool::AddWall:
        for (const Point p : stroke.cells)
            if (m.isFloor(p.x, p.y))
                take(p);
        break;
    case Tool::RemoveWall: {
        // Each wall removed makes walls of the rock behind it.
        std::set<std::pair<int, int>> dug;
        const auto floor = [&](int x, int y) { return m.isFloor(x, y) || dug.contains({x, y}); };
        for (const Point p : stroke.cells) {
            if (floor(p.x, p.y))
                continue;
            bool wall = false;
            for (int dy = -1; dy <= 1 && !wall; ++dy)
                for (int dx = -1; dx <= 1 && !wall; ++dx)
                    wall = floor(p.x + dx, p.y + dy);
            if (wall) {
                dug.insert({p.x, p.y});
                take(p);
            }
        }
        break;
    }
    case Tool::Opening: {
        std::set<std::pair<int, int>> seen;
        for (const Point p : stroke.cells)
            for (const Point q : openingAt(m, p))
                if (seen.insert({q.x, q.y}).second)
                    take(q);
        break;
    }
    case Tool::WoodDoor:
    case Tool::IronDoor: {
        std::set<std::pair<int, int>> taken;
        for (const Point p : stroke.cells) {
            if (!m.isFloor(p.x, p.y) || doorAt(m, p) || taken.contains({p.x, p.y}))
                continue;
            const Door door = fitDoor(m, p, stroke.tool == Tool::IronDoor);
            const std::vector<Point> cells = cellsOf(door);
            if (std::any_of(cells.begin(), cells.end(), [&](Point q) { return doorAt(m, q) || taken.contains({q.x, q.y}); }))
                continue;
            for (const Point q : cells)
                taken.insert({q.x, q.y});
            out.doors.push_back(door);
        }
        break;
    }
    case Tool::RemoveDoor:
        for (const Point p : stroke.cells)
            if (const Door* door = doorAt(m, p); door && std::none_of(out.doors.begin(), out.doors.end(), [&](const Door& d) { return d.id == door->id; }))
                out.doors.push_back(*door);
        break;
    case Tool::Flood:
    case Tool::Dry:
        for (const Point p : stroke.cells)
            if (m.isFloor(p.x, p.y) && (m.water[p] != 0) != (stroke.tool == Tool::Flood))
                take(p);
        break;
    case Tool::Cut:
    case Tool::Rounded:
    case Tool::Natural:
        for (const Point p : stroke.cells)
            if (m.isFloor(p.x, p.y) && m.smoothness[p] != smoothnessOf(stroke.tool))
                take(p);
        break;
    }
    return out;
}

Rect boundsAfter(const Map& m, const Stroke& stroke)
{
    return makesFloors(stroke.tool) ? grownBounds(m, boxOf(plan(m, stroke).cells)) : Rect{0, 0, m.width(), m.height()};
}

Rect boundsAfter(const Map& m, const Rect& area, Fill fill)
{
    const bool floors = fill == Fill::Room || fill == Fill::NewRoom || fill == Fill::Corridor;
    return floors ? grownBounds(m, area) : Rect{0, 0, m.width(), m.height()};
}

// --- Changes ---------------------------------------------------------------------

EditResult applyStroke(Dungeon& d, const Stroke& stroke)
{
    Plan p = plan(d, stroke);
    EditResult out;
    if (p.cells.empty() && p.doors.empty())
        return out;
    Changes& c = out.changes;
    if (makesFloors(stroke.tool)) {
        growFor(d, boxOf(p.cells), out);
        for (Point& q : p.cells)
            q = moved(q, out.shift);
    }

    switch (stroke.tool) {
    case Tool::RoomFloor: {
        const bool fresh = p.room < 0;
        const int room = fresh ? addRoom(d, Role::Hall, Shape::Rectangle) : p.room;
        const std::uint8_t smooth = fresh ? 0 : smoothnessOfRoom(d, room);
        c.rooms.insert(room); // removed by tidy() if it got nothing
        for (const Point q : p.cells)
            setFloor(d, q, room, smooth, c);
        break;
    }
    case Tool::CorridorFloor: {
        std::vector<Point> path;
        for (const Point q : stroke.cells)
            path.push_back(moved(q, out.shift));
        const std::uint8_t smooth = smoothnessNear(d, path.front());
        for (const Point q : p.cells)
            setFloor(d, q, -1, smooth, c);
        addCorridor(d, std::move(path), 1, c);
        break;
    }
    case Tool::EraseFloor:
    case Tool::AddWall:
        for (const Point q : p.cells)
            setRock(d, q, c);
        break;
    case Tool::RemoveWall:
        for (const Point q : p.cells)
            removeWall(d, q, c);
        break;
    case Tool::Opening:
        for (const Point q : stroke.cells) {
            const Way way = wayThrough(d, moved(q, out.shift));
            for (const Point r : way.cells)
                setFloor(d, r, way.room, way.smoothness, c);
        }
        break;
    case Tool::WoodDoor:
    case Tool::IronDoor:
        for (const Door& door : p.doors)
            addDoor(d, door, c);
        break;
    case Tool::RemoveDoor:
        for (const Door& door : p.doors)
            removeDoor(d, door.id, c);
        break;
    case Tool::Flood:
    case Tool::Dry:
        for (const Point q : p.cells)
            setWater(d, q, stroke.tool == Tool::Flood, c);
        break;
    case Tool::Cut:
    case Tool::Rounded:
    case Tool::Natural:
        for (const Point q : p.cells)
            setSmoothness(d, q, smoothnessOf(stroke.tool), c);
        break;
    }
    finishEdit(d, c);
    return out;
}

EditResult fillArea(Dungeon& d, const Rect& area, Fill fill)
{
    EditResult out;
    if (area.w <= 0 || area.h <= 0)
        return out;
    std::vector<Point> cells;
    for (int y = area.y; y < area.y + area.h; ++y)
        for (int x = area.x; x < area.x + area.w; ++x)
            cells.push_back({x, y});
    Changes& c = out.changes;
    const bool floors = fill == Fill::Room || fill == Fill::NewRoom || fill == Fill::Corridor;
    // Chosen before the map grows: it would move the cells.
    const int touched = fill == Fill::Room ? roomTouched(d, cells) : -1;
    if (floors) {
        growFor(d, area, out);
        for (Point& p : cells)
            p = moved(p, out.shift);
    }

    switch (fill) {
    case Fill::Erase:
        for (const Point p : cells)
            setRock(d, p, c);
        break;
    case Fill::Room:
    case Fill::NewRoom: {
        const bool fresh = touched < 0;
        const int room = fresh ? addRoom(d, Role::Hall, Shape::Rectangle) : touched;
        const std::uint8_t smooth = fresh ? 0 : smoothnessOfRoom(d, room);
        c.rooms.insert(room);
        for (const Point p : cells)
            setFloor(d, p, room, smooth, c);
        break;
    }
    case Fill::Corridor: {
        for (const Point p : cells)
            setFloor(d, p, -1, smoothnessNear(d, p), c);
        // Along the middle of its longest side.
        const Point corner = moved({area.x, area.y}, out.shift);
        std::vector<Point> path;
        if (area.w >= area.h)
            for (int x = 0; x < area.w; ++x)
                path.push_back({corner.x + x, corner.y + area.h / 2});
        else
            for (int y = 0; y < area.h; ++y)
                path.push_back({corner.x + area.w / 2, corner.y + y});
        addCorridor(d, std::move(path), std::min(area.w, area.h), c);
        break;
    }
    case Fill::Flood:
    case Fill::Dry:
        for (const Point p : cells)
            setWater(d, p, fill == Fill::Flood, c);
        break;
    case Fill::Cut:
    case Fill::Rounded:
    case Fill::Natural:
        for (const Point p : cells)
            setSmoothness(d, p, fill == Fill::Natural ? 2 : fill == Fill::Rounded ? 1 : 0, c);
        break;
    }
    finishEdit(d, c);
    return out;
}

EditResult setRole(Dungeon& d, int id, Role role)
{
    EditResult out;
    Room* room = d.findRoom(id);
    if (!room || room->role == role)
        return out;
    room->role = role;
    // The floor of a room shows its role.
    out.changes.add(room->bounds);
    finishEdit(d, out.changes);
    return out;
}

EditResult editDoor(Dungeon& d, const Door& door)
{
    EditResult out;
    changeDoor(d, door, out.changes);
    finishEdit(d, out.changes);
    return out;
}

EditResult deleteDoor(Dungeon& d, int id)
{
    EditResult out;
    removeDoor(d, id, out.changes);
    finishEdit(d, out.changes);
    return out;
}

void finishEdit(Dungeon& d, Changes& changes)
{
    if (changes.empty())
        return;
    tidy(d, changes);
    if (changes.cells.w > 0)
        tidyDecor(d, changes.cells);
    markManual(d);
    ++d.edits;
}

Point growDungeon(Dungeon& d, const Rect& box, int margin)
{
    const Point shift = growToHold(d, box, margin);
    const auto dx = static_cast<float>(shift.x), dy = static_cast<float>(shift.y);
    for (Prop& p : d.props)
        p.x += dx, p.y += dy;
    for (Light& l : d.lights)
        l.x += dx, l.y += dy;
    return shift;
}

const char* label(Tool tool)
{
    static const char* const names[] = {"Sol de salle", "Sol de couloir", "Effacer le sol", "Ajouter un mur", "Retirer un mur", "Ouvrir un passage",
        "Porte en bois", "Porte en fer", "Retirer une porte", "Inonder", "Assécher", "Taillé", "Arrondi", "Naturel"};
    static_assert(std::size(names) == static_cast<std::size_t>(Tool::Natural) + 1);
    return names[static_cast<int>(tool)];
}

const char* label(Fill fill)
{
    static const char* const names[] = {"Effacer", "Sol de salle", "Nouvelle salle", "Couloir", "Inonder", "Assécher", "Taillé", "Arrondi", "Naturel"};
    static_assert(std::size(names) == static_cast<std::size_t>(Fill::Natural) + 1);
    return names[static_cast<int>(fill)];
}

} // namespace dg
