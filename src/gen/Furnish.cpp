#include "gen/Steps.hpp"

#include "dg/algo/Path.hpp"

#include <algorithm>
#include <cmath>

namespace dg {

namespace {

// Walking distance from a cell to every floor cell, -1 when unreachable.
Grid<int> floodDistance(const Dungeon& d, Point start)
{
    return flood(d.width(), d.height(), start, [&](Point p) { return d.isFloor(p.x, p.y); }).distances();
}

struct Tint {
    float r, g, b;
};

Tint flameTint(Role role)
{
    switch (role) {
    case Role::Boss: return {1.05f, 0.34f, 0.22f};
    case Role::Crypt: return {0.45f, 1.0f, 0.42f};
    case Role::Ritual: return {0.72f, 0.30f, 1.20f};
    case Role::Treasure: return {1.25f, 0.88f, 0.34f};
    case Role::Flooded: return {0.25f, 0.80f, 0.95f};
    default: return {1.12f, 0.68f, 0.36f};
    }
}

class Furnisher {
public:
    Furnisher(Dungeon& dungeon, Rng& random) : d(dungeon), rng(random), busy(dungeon.cells.size(), false)
    {
        // Keep the ways through the rooms clear.
        for (const Corridor& c : d.corridors)
            for (const Point p : c.path)
                busy[d.index(p.x, p.y)] = true;
    }

    void run()
    {
        dryLand();
        for (const Room& room : d.rooms)
            furnishRoom(room);
        corridors();
        clutter();
    }

private:
    Dungeon& d;
    Rng& rng;
    std::vector<bool> busy;

    bool isFree(Point p) const { return d.at(p.x, p.y) == Cell::Room && !busy[d.index(p.x, p.y)] && !d.water[d.index(p.x, p.y)]; }

    void prop(PropKind kind, float x, float y, float size = 1.f, float angle = 0.f)
    {
        // A table covers its cell and the next one, and is drawn on both.
        if (kind == PropKind::Table)
            x += 0.5f;
        d.props.push_back({kind, x, y, size, angle, static_cast<std::uint32_t>(rng.next() >> 32)});
    }

    void light(LightKind kind, float x, float y, float radius, Tint t)
    {
        d.lights.push_back({kind, x, y, radius, t.r, t.g, t.b});
    }

    // Prop centred on a cell, with a little disorder.
    void drop(PropKind kind, Point p, float size = 1.f, float jitter = 0.f, bool spin = false)
    {
        busy[d.index(p.x, p.y)] = true;
        const float angle = spin ? rng.real(0.f, 6.283f) : 0.f;
        const float dy = rng.real(-jitter, jitter), dx = rng.real(-jitter, jitter);
        prop(kind, static_cast<float>(p.x) + 0.5f + dx, static_cast<float>(p.y) + 0.5f + dy, size, angle);
    }

    void torch(Point floor, Tint t, float radius)
    {
        const float x = static_cast<float>(floor.x) + 0.5f, y = static_cast<float>(floor.y);
        prop(PropKind::Torch, x, y - 0.3f);
        light(LightKind::Flame, x, y - 0.42f, radius, t);
    }

    void brazier(Point p, Tint t, float radius = 6.f)
    {
        drop(PropKind::Brazier, p);
        light(LightKind::Flame, static_cast<float>(p.x) + 0.5f, static_cast<float>(p.y) + 0.3f, radius, t);
    }

    void candle(float x, float y, Tint t, float radius = 2.6f)
    {
        prop(PropKind::Candle, x, y);
        light(LightKind::Candle, x, y - 0.2f, radius, t);
    }

    bool interior(Point p, int margin = 1) const
    {
        for (int dy = -margin; dy <= margin; ++dy)
            for (int dx = -margin; dx <= margin; ++dx)
                if (d.at(p.x + dx, p.y + dy) != Cell::Room)
                    return false;
        return true;
    }

    std::vector<Point> freeCells(const Room& room, int margin)
    {
        std::vector<Point> out;
        for (const Point p : room.cells)
            if (isFree(p) && interior(p, margin))
                out.push_back(p);
        rng.shuffle(out);
        return out;
    }

    void scatter(const Room& room, PropKind kind, int count, int margin, float size = 1.f, float jitter = 0.25f, bool spin = false)
    {
        for (const Point p : freeCells(room, margin)) {
            if (count-- <= 0)
                break;
            drop(kind, p, size * rng.real(0.85f, 1.15f), jitter, spin);
        }
    }

    // Floor cells right below a straight wall.
    bool underWall(Point p) const
    {
        // The straight sides of a polygon hold torches as well.
        const int id = d.roomAt(p.x, p.y);
        const bool polygon = id >= 0 && d.rooms[static_cast<std::size_t>(id)].shape == Shape::Polygon;
        return d.isFloor(p.x, p.y) && !d.isFloor(p.x, p.y - 1) && !d.isFloor(p.x - 1, p.y - 1) && !d.isFloor(p.x + 1, p.y - 1)
            && d.isFloor(p.x - 1, p.y) && d.isFloor(p.x + 1, p.y) && (polygon || d.smoothness[d.index(p.x, p.y)] == 0);
    }

    void wallTorches(const Room& room, Tint tint)
    {
        const int step = rng.range(4, 6);
        int lastX = -100, lastY = -100;
        for (const Point p : room.cells) {
            if (!underWall(p) || (p.y == lastY && p.x - lastX < step))
                continue;
            torch(p, tint, 6.2f);
            lastX = p.x, lastY = p.y;
        }
    }

    void water(const Room& room, int percent)
    {
        for (const Point p : room.cells)
            if (interior(p) && rng.chance(percent))
                d.water[d.index(p.x, p.y)] = 1;
        // Two majority passes turn the noise into puddles.
        for (int pass = 0; pass < 2; ++pass) {
            const auto old = d.water;
            for (const Point p : room.cells) {
                int n = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        n += old[d.index(p.x + dx, p.y + dy)];
                d.water[d.index(p.x, p.y)] = interior(p) && n >= 5;
            }
        }
    }

    // The lakes of the layout spare the ways and the rooms which matter.
    void dryLand()
    {
        for (const Corridor& c : d.corridors)
            for (const Point p : c.path)
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                        d.water[d.index(p.x + dx, p.y + dy)] = 0;
        for (const Room& room : d.rooms)
            if (room.role == Role::Entrance || room.role == Role::Boss || room.role == Role::Treasure)
                for (const Point p : room.cells)
                    d.water[d.index(p.x, p.y)] = 0;
    }

    void pillars(const Room& room)
    {
        const Rect& b = room.bounds;
        const int step = 3;
        // Centred so that the grid is symmetrical in the room.
        const int ox = ((b.w - 1) % step) / 2, oy = ((b.h - 1) % step) / 2;
        for (const Point p : room.cells)
            if ((p.x - b.x - ox) % step == 0 && (p.y - b.y - oy) % step == 0 && isFree(p) && interior(p))
                drop(PropKind::Pillar, p);
    }

    void furnishRoom(const Room& room)
    {
        const Tint tint = flameTint(room.role);
        const float cx = static_cast<float>(room.center.x) + 0.5f, cy = static_cast<float>(room.center.y) + 0.5f;
        const int area = static_cast<int>(room.cells.size());
        const std::size_t lightsBefore = d.lights.size();
        const auto clearAround = [&](int r) {
            for (int y = room.center.y - r; y <= room.center.y + r; ++y)
                for (int x = room.center.x - r; x <= room.center.x + r; ++x)
                    busy[d.index(x, y)] = true;
        };
        const auto braziersAround = [&](int r) {
            for (const Point o : {Point{-r, -r}, Point{r, -r}, Point{-r, r}, Point{r, r}}) {
                const Point p{room.center.x + o.x, room.center.y + o.y};
                if (d.roomAt(p.x, p.y) == room.id)
                    brazier(p, tint, 6.5f);
            }
        };

        switch (room.role) {
        case Role::Entrance:
            prop(PropKind::Stairs, cx, cy);
            clearAround(1);
            braziersAround(2);
            scatter(room, PropKind::Rubble, 2, 0);
            break;
        case Role::Boss:
            prop(PropKind::Carpet, cx, cy, interior(room.center, 2) ? 2.2f : 1.3f);
            prop(PropKind::Throne, cx, cy);
            clearAround(1);
            braziersAround(2);
            scatter(room, PropKind::Skull, 4, 0, 1.f, 0.3f, true);
            scatter(room, PropKind::Blood, 4, 0, 1.4f, 0.3f, true);
            break;
        case Role::Treasure:
            drop(PropKind::Chest, room.center, 1.15f);
            scatter(room, PropKind::Chest, rng.range(1, 2), 0, 1.f, 0.1f);
            scatter(room, PropKind::Gold, std::clamp(area / 6, 4, 12), 0, 1.f, 0.3f);
            candle(cx + 0.8f, cy + 0.3f, tint, 4.5f);
            break;
        case Role::Hall:
            pillars(room);
            break;
        case Role::Crypt:
            for (const Point p : room.cells) {
                const Point below{p.x, p.y + 1};
                if ((p.x - room.bounds.x) % 3 == 1 && (p.y - room.bounds.y) % 4 == 1 && isFree(p) && isFree(below) && interior(p)) {
                    busy[d.index(p.x, p.y)] = busy[d.index(below.x, below.y)] = true;
                    prop(PropKind::Sarcophagus, static_cast<float>(p.x) + 0.5f, static_cast<float>(p.y) + 1.f);
                }
            }
            scatter(room, PropKind::Bones, 3, 0, 1.f, 0.3f, true);
            break;
        case Role::Library:
            for (const Point p : room.cells)
                if (underWall(p) && isFree(p) && (p.x - room.bounds.x) % 5 != 2)
                    drop(PropKind::Bookshelf, p);
            for (const Point p : freeCells(room, 1)) {
                if (!isFree({p.x + 1, p.y}) || !interior({p.x + 1, p.y}))
                    continue;
                busy[d.index(p.x + 1, p.y)] = true;
                drop(PropKind::Table, p);
                candle(static_cast<float>(p.x) + 0.8f, static_cast<float>(p.y) + 0.35f, tint, 4.f);
                break;
            }
            break;
        case Role::Ritual: {
            const int r = interior(room.center, 2) ? 2 : 1;
            const float radius = static_cast<float>(r) + 0.3f;
            prop(PropKind::RuneCircle, cx, cy, radius);
            light(LightKind::Glow, cx, cy, 7.f, {0.85f, 0.25f, 1.3f});
            clearAround(r);
            for (int i = 0; i < 5; ++i) {
                const float a = -1.5708f + static_cast<float>(i) * 1.25664f;
                candle(cx + std::cos(a) * radius, cy + std::sin(a) * radius, {1.1f, 0.55f, 0.6f}, 2.f);
            }
            break;
        }
        case Role::Ossuary:
            scatter(room, PropKind::Skull, area / 9, 0, 1.f, 0.3f, true);
            scatter(room, PropKind::Bones, area / 6, 0, 1.f, 0.3f, true);
            break;
        case Role::Flooded:
            water(room, 62);
            scatter(room, PropKind::Rubble, area / 18, 0);
            break;
        case Role::Guard:
            scatter(room, PropKind::Barrel, rng.range(2, 4) + area / 40, 0, 1.f, 0.1f);
            scatter(room, PropKind::Crate, rng.range(2, 4), 0, 1.f, 0.1f, true);
            scatter(room, PropKind::Table, 1 + area / 70, 1);
            break;
        case Role::Grotto:
            if (rng.chance(60))
                water(room, 48);
            scatter(room, PropKind::Stalagmite, area / 16 + 1, 0);
            break;
        }

        if (room.shape == Shape::Cave || room.role == Role::Flooded) {
            for (const Point p : freeCells(room, 0)) {
                if (!rng.chance(4))
                    continue;
                drop(PropKind::Mushroom, p, 1.f, 0.2f);
                light(LightKind::Glow, static_cast<float>(p.x) + 0.5f, static_cast<float>(p.y) + 0.5f, 3.4f, {0.16f, 0.62f, 0.66f});
            }
        }
        wallTorches(room, tint);

        // No room stays in the dark.
        if (d.lights.size() - lightsBefore < static_cast<std::size_t>(1 + area / 55)) {
            int wanted = 1 + area / 55 - static_cast<int>(d.lights.size() - lightsBefore);
            for (const Point p : freeCells(room, 0)) {
                if (wanted-- <= 0)
                    break;
                brazier(p, tint);
            }
            if (d.lights.size() == lightsBefore)
                candle(cx, cy, tint, 5.f);
        }
    }

    void corridors()
    {
        std::vector<Point> placed;
        for (int y = 1; y < d.height() - 1; ++y)
            for (int x = 1; x < d.width() - 1; ++x) {
                const Point p{x, y};
                if (d.at(x, y) != Cell::Corridor || d.isFloor(x, y - 1) || d.smoothness[d.index(x, y)] != 0)
                    continue;
                const bool crowded = std::any_of(placed.begin(), placed.end(),
                    [&](Point o) { return std::abs(o.x - x) + std::abs(o.y - y) < 8; });
                const bool door = std::any_of(d.doors.begin(), d.doors.end(),
                    [&](const Door& o) { return std::abs(o.pos.x - x) < 3 && std::abs(o.pos.y - y) < 3; });
                if (crowded || door || !rng.chance(60))
                    continue;
                torch(p, flameTint(Role::Hall), 5.2f);
                placed.push_back(p);
            }
    }

    // Small details all over the place.
    void clutter()
    {
        for (int y = 1; y < d.height() - 1; ++y)
            for (int x = 1; x < d.width() - 1; ++x) {
                const Point p{x, y};
                if (!d.isFloor(x, y) || d.water[d.index(x, y)])
                    continue;
                const bool wallNW = !d.isFloor(x - 1, y) && !d.isFloor(x, y - 1), wallNE = !d.isFloor(x + 1, y) && !d.isFloor(x, y - 1);
                if ((wallNW || wallNE) && rng.chance(30)) {
                    prop(PropKind::Web, static_cast<float>(x) + (wallNW ? 0.f : 1.f), static_cast<float>(y), wallNW ? 1.f : -1.f);
                    continue;
                }
                const int roll = rng.range(0, 999);
                if (busy[d.index(x, y)] && roll < 40)
                    continue;
                if (roll < 10)
                    drop(PropKind::Rubble, p, 0.8f, 0.2f);
                else if (roll < 18)
                    drop(PropKind::Bones, p, 0.8f, 0.2f, true);
                else if (roll < 24)
                    drop(PropKind::Blood, p, 1.f, 0.2f, true);
                else if (roll < 27)
                    drop(PropKind::Skull, p, 0.9f, 0.2f, true);
            }
        for (const Room& room : d.rooms)
            if (room.role == Role::Hall || room.role == Role::Boss || room.role == Role::Guard)
                for (const Point p : room.cells)
                    if (underWall(p) && rng.chance(22)) {
                        const float x = static_cast<float>(p.x) + 0.5f, y = static_cast<float>(p.y) - 0.3f;
                        const bool torchHere = std::any_of(d.lights.begin(), d.lights.end(),
                            [&](const Light& l) { return std::abs(l.x - x) < 0.9f && std::abs(l.y - y) < 0.9f; });
                        if (!torchHere)
                            prop(PropKind::Banner, x, y);
                    }
    }
};

} // namespace

void assignRoles(Dungeon& d, Rng& rng, const std::vector<bool>& themed)
{
    if (d.rooms.empty() || (!d.seed.hybrid() && d.seed.algorithm == Algorithm::Grammar))
        return; // the grammar has already chosen them
    const auto reach = [&](const Grid<int>& dist, const Room& r) { return dist[d.index(r.center.x, r.center.y)]; };

    // Entrance and throne room sit as far apart as possible.
    const auto probe = floodDistance(d, rng.pick(d.rooms).center);
    Room* entrance = &*std::max_element(d.rooms.begin(), d.rooms.end(), [&](const Room& a, const Room& b) { return reach(probe, a) < reach(probe, b); });
    const auto dist = floodDistance(d, entrance->center);
    const auto bossScore = [&](const Room& r) { return reach(dist, r) * std::min(static_cast<int>(r.cells.size()), 80); };
    Room* boss = &*std::max_element(d.rooms.begin(), d.rooms.end(), [&](const Room& a, const Room& b) { return bossScore(a) < bossScore(b); });

    for (Room& r : d.rooms) {
        if (!themed.empty() && themed[static_cast<std::size_t>(r.id)]) {
            // There is only one of each in the whole dungeon.
            if (r.role == Role::Entrance)
                r.role = Role::Hall;
            else if (r.role == Role::Boss)
                r.role = Role::Guard;
        } else if (r.shape == Shape::Cave) {
            r.role = rng.pick(std::vector<Role>{Role::Grotto, Role::Grotto, Role::Grotto, Role::Ossuary, Role::Flooded});
        } else {
            std::vector<Role> pool{Role::Hall, Role::Hall, Role::Guard, Role::Guard, Role::Crypt, Role::Crypt, Role::Ossuary, Role::Flooded, Role::Ritual};
            if (r.shape != Shape::Ellipse && r.shape != Shape::Diamond && r.shape != Shape::Polygon && r.shape != Shape::Ring)
                pool.insert(pool.end(), {Role::Library, Role::Library});
            r.role = rng.pick(pool);
            // Rings have a core of rock instead of a centre.
            if (r.role == Role::Ritual && r.shape == Shape::Ring)
                r.role = Role::Crypt;
            // The circle needs some room around the centre.
            if (r.role == Role::Ritual && r.shape == Shape::Ragged)
                for (int dy = -2; dy <= 2; ++dy)
                    for (int dx = -2; dx <= 2; ++dx)
                        if (d.roomAt(r.center.x + dx, r.center.y + dy) != r.id)
                            r.role = Role::Ossuary;
        }
    }
    boss->role = Role::Boss;
    entrance->role = Role::Entrance;

    // Treasures hide in the dead ends.
    std::vector<Room*> deadEnds;
    for (Room& r : d.rooms)
        if (&r != boss && &r != entrance && r.degree <= 1)
            deadEnds.push_back(&r);
    if (deadEnds.empty()) { // everything loops: take the least visited room
        for (Room& r : d.rooms)
            if (&r != boss && &r != entrance && (deadEnds.empty() || r.degree < deadEnds[0]->degree))
                deadEnds.assign(1, &r);
    }
    rng.shuffle(deadEnds);
    const std::size_t treasures = 1 + d.rooms.size() / 14;
    for (std::size_t i = 0; i < std::min(treasures, deadEnds.size()); ++i)
        deadEnds[i]->role = Role::Treasure;
}

void furnish(Dungeon& d, Rng& rng)
{
    Furnisher(d, rng).run();
}

std::string dungeonName(Algorithm algorithm, Rng& rng)
{
    static const std::vector<std::string> built{"Les Cryptes", "Le Tombeau", "Les Oubliettes", "La Nécropole", "Le Sanctuaire", "Les Geôles", "Le Labyrinthe", "Les Catacombes", "La Citadelle"};
    static const std::vector<std::string> wild{"Les Cavernes", "Le Gouffre", "Les Abysses", "L'Antre", "Les Profondeurs", "Les Tanières"};
    static const std::vector<std::string> start{"Vor", "Mal", "Kar", "Az", "Ul", "Dra", "Mor", "Nec", "Zha", "Bael", "Ith", "Gor", "Sar", "Vel", "Oth"};
    static const std::vector<std::string> middle{"", "", "a", "o", "ra", "gu", "the", "xi", "du"};
    static const std::vector<std::string> end{"goth", "zar", "keth", "mir", "dûn", "rath", "nax", "thul", "vane", "grim", "loth"};

    const std::string place = rng.pick(isNatural(algorithm) ? wild : built);
    const std::string first = rng.pick(start);
    const std::string last = rng.pick(end), link = rng.pick(middle);
    const std::string owner = first + link + last;
    const bool vowel = std::string("AEIOU").find(first[0]) != std::string::npos;
    return place + (vowel ? " d'" : " de ") + owner;
}

} // namespace dg
