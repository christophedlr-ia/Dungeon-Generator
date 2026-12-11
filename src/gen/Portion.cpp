#include "gen/Portion.hpp"

#include "gen/Steps.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace dg {

namespace {

constexpr int Border = 5; // rock around the floors, where corridors may run later on

// Corridors may open the walls where torches and banners hang.
void removeHanging(Dungeon& d)
{
    for (const Prop& p : d.props)
        if (p.kind == PropKind::Torch && d.isFloor(static_cast<int>(p.x), static_cast<int>(p.y)))
            std::erase_if(d.lights, [&](const Light& l) { return l.kind == LightKind::Flame && std::abs(l.x - p.x) < 0.1f && std::abs(l.y - p.y) < 0.2f; });
    std::erase_if(d.props, [&](const Prop& p) {
        return (p.kind == PropKind::Torch || p.kind == PropKind::Banner) && d.isFloor(static_cast<int>(p.x), static_cast<int>(p.y));
    });
}

} // namespace

Dungeon cropped(const Dungeon& plan)
{
    int x0 = plan.width(), y0 = plan.height(), x1 = 0, y1 = 0;
    for (int y = 0; y < plan.height(); ++y)
        for (int x = 0; x < plan.width(); ++x)
            if (plan.isFloor(x, y))
                x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
    Dungeon out;
    out.seed = plan.seed;
    out.name = plan.name;
    out.resize(x1 - x0 + 1 + 2 * Border, y1 - y0 + 1 + 2 * Border);
    insertPart(out, plan, {Border - x0, Border - y0});
    return out;
}

Dungeon generatePortion(const PortionRequest& request)
{
    const bool counted = request.rooms > 0 && choosesRooms(request.algorithm);
    const Seed seed{request.algorithm, request.size, request.text};
    const std::uint64_t hash = hashText(seed.code() + "/portion/" + std::to_string(counted ? request.rooms : 0));

    // Draws again as long as the number of rooms is not the right one, with more
    // space when they do not all fit.
    int scale = 100;
    Dungeon d;
    int closest = -1;
    for (int tries = 0; tries < (counted ? 12 : 1) && closest != 0; ++tries) {
        Dungeon plan;
        plan.seed = seed;
        plan.wantedRooms = counted ? request.rooms : 0;
        const Point size = sizeOf(request.size);
        plan.resize(size.x * scale / 100, size.y * scale / 100);
        drawPlan(plan, hash + static_cast<std::uint64_t>(tries));
        const int miss = counted ? std::abs(static_cast<int>(plan.rooms.size()) - request.rooms) : 0;
        if (counted && static_cast<int>(plan.rooms.size()) < request.rooms)
            scale = std::min(scale + 4, 120);
        if (!plan.rooms.empty() && (closest < 0 || miss < closest)) {
            closest = miss;
            d = std::move(plan);
        }
    }

    Rng doors(hash, "doors"), roles(hash, "roles"), furniture(hash, "furniture"), name(hash, "name");
    placeDoors(d, doors);
    assignRoles(d, roles);
    for (Room& room : d.rooms) {
        const bool cave = room.shape == Shape::Cave;
        if (room.role == Role::Entrance && !request.entrance)
            room.role = cave ? Role::Grotto : Role::Hall;
        else if (room.role == Role::Boss && !request.throne)
            room.role = cave ? Role::Grotto : Role::Guard;
    }
    furnish(d, furniture);
    d.name = dungeonName(request.algorithm, name);
    return cropped(d);
}

void markManual(Dungeon& d)
{
    // The seed alone does not rebuild this map any more.
    if (d.additions == 0 && d.edits == 0 && !d.seed.text.empty() && !d.origin.code.ends_with('*')) {
        d.origin.code += '*';
        d.origin.algorithm += "+manual";
    }
}

Dungeon blankDungeon(DungeonSize size)
{
    Dungeon d;
    d.seed.size = size;
    d.author = author();
    d.origin = {"MANUEL", "manual", id(size), ""};
    d.name = "Carte vierge";
    const Point cells = sizeOf(size);
    d.resize(cells.x, cells.y);
    return d;
}

bool fits(const Map& map, const Map& portion, Point at, bool mayTouch)
{
    const auto clash = [&](Cell cell, Cell other, bool same) {
        return other != Cell::Rock && (same || !mayTouch || (cell == Cell::Room && other == Cell::Room));
    };
    for (int y = 0; y < portion.height(); ++y)
        for (int x = 0; x < portion.width(); ++x)
            if (portion.isFloor(x, y))
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        if (clash(portion.at(x, y), map.at(at.x + x + dx, at.y + y + dy), dx == 0 && dy == 0))
                            return false;
    return true;
}

Rect extended(const Map& map, const Map& portion, Point at)
{
    const int x = std::min(0, at.x), y = std::min(0, at.y);
    return {x, y, std::max(map.width(), at.x + portion.width()) - x, std::max(map.height(), at.y + portion.height()) - y};
}

Dungeon placePortion(const Dungeon& map, const Dungeon& portion, Point at)
{
    const Rect bounds = extended(map, portion, at);
    Dungeon out;
    out.seed = map.seed;
    out.mazeWidth = map.mazeWidth;
    out.author = map.author;
    out.origin = map.origin;
    out.edits = map.edits;
    markManual(out);
    out.name = map.rooms.empty() && map.additions == 0 && map.edits == 0 ? portion.name : map.name;
    out.additions = map.additions + 1;
    out.resize(bounds.w, bounds.h);
    insertPart(out, map, {-bounds.x, -bounds.y}, true);
    insertPart(out, portion, {at.x - bounds.x, at.y - bounds.y});
    removeHanging(out);
    return out;
}

} // namespace dg
