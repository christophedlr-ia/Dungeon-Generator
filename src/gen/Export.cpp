#include "gen/Export.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace dg {

namespace {

// --- Identifiers: part of the format, never rename them ------------------------

const char* id(Algorithm a)
{
    static const char* const ids[] = {"partition", "scatter", "cavern", "voronoi", "random-walk", "prim-maze", "perlin", "wave", "l-system",
        "aggregation", "grammar", "simplex", "backtracking", "diamond-square"};
    static_assert(std::size(ids) == AlgorithmCount);
    return ids[static_cast<int>(a)];
}

const char* id(DungeonSize s)
{
    static const char* const ids[] = {"small", "medium", "large"};
    return ids[static_cast<int>(s)];
}

const char* id(Shape s)
{
    static const char* const ids[] = {"rectangle", "octagon", "ellipse", "diamond", "cross", "corner", "tee", "ring", "composite", "cave", "polygon", "ragged"};
    static_assert(std::size(ids) == ShapeCount);
    return ids[static_cast<int>(s)];
}

const char* id(Role r)
{
    static const char* const ids[] = {"entrance", "boss", "treasure", "hall", "crypt", "library", "ritual", "ossuary", "flooded", "guard", "grotto"};
    return ids[static_cast<int>(r)];
}

const char* id(PropKind k)
{
    static const char* const ids[] = {"stairs", "throne", "carpet", "pillar", "sarcophagus", "chest", "gold", "bookshelf", "table", "rune-circle", "bones",
        "skull", "barrel", "crate", "rubble", "blood", "web", "mushroom", "stalagmite", "candle", "brazier", "torch", "banner"};
    static_assert(std::size(ids) == static_cast<std::size_t>(PropKind::Banner) + 1);
    return ids[static_cast<int>(k)];
}

const char* id(LightKind k)
{
    static const char* const ids[] = {"flame", "candle", "glow"};
    return ids[static_cast<int>(k)];
}

bool isSolid(PropKind k)
{
    switch (k) {
    case PropKind::Throne:
    case PropKind::Pillar:
    case PropKind::Sarcophagus:
    case PropKind::Chest:
    case PropKind::Bookshelf:
    case PropKind::Table:
    case PropKind::Barrel:
    case PropKind::Crate:
    case PropKind::Stalagmite:
    case PropKind::Brazier: return true;
    default: return false;
    }
}

bool onWall(PropKind k)
{
    return k == PropKind::Torch || k == PropKind::Banner;
}

// --- JSON values ----------------------------------------------------------------

std::string quote(std::string_view text)
{
    std::string out = "\"";
    for (const char c : text) {
        if (c == '"' || c == '\\')
            out += '\\';
        out += c; // neither the seeds nor the labels hold control characters
    }
    return out + '"';
}

std::string num(int value)
{
    return std::to_string(value);
}

// Does not depend on the locale, unlike the streams.
std::string num(float value)
{
    const float rounded = std::round(value * 1000.f) / 1000.f + 0.f; // no "-0"
    char buffer[32];
    const auto result = std::to_chars(buffer, buffer + sizeof buffer, rounded, std::chars_format::fixed, 3);
    std::string out(buffer, result.ptr);
    out.erase(out.find_last_not_of('0') + 1);
    if (out.back() == '.')
        out.pop_back();
    return out;
}

std::string cell(Point p)
{
    return '[' + num(p.x) + ", " + num(p.y) + ']';
}

std::string cells(const std::vector<Point>& points)
{
    std::string out = "[";
    for (const Point p : points)
        out += (out.size() > 1 ? ", " : "") + cell(p);
    return out + ']';
}

std::string roomId(int room)
{
    return room >= 0 ? num(room) : "null";
}

// One element per line: easy to read and to compare.
std::string list(const std::vector<std::string>& items, const char* indent)
{
    if (items.empty())
        return "[]";
    std::string out = "[";
    for (std::size_t i = 0; i < items.size(); ++i)
        out += std::string(i ? "," : "") + '\n' + indent + "  " + items[i];
    return out + '\n' + indent + ']';
}

// --- Content --------------------------------------------------------------------

char tile(const Dungeon& d, int x, int y)
{
    switch (d.at(x, y)) {
    case Cell::Corridor: return ':';
    case Cell::Room: return d.water[d.index(x, y)] ? '~' : '.';
    case Cell::Rock: break;
    }
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (d.isFloor(x + dx, y + dy))
                return '#';
    return ' ';
}

std::string grid(const Dungeon& d)
{
    std::vector<std::string> tiles, rooms;
    for (int y = 0; y < d.height; ++y) {
        std::string line, ids;
        for (int x = 0; x < d.width; ++x) {
            line += tile(d, x, y);
            ids += (x ? "," : "") + num(d.roomAt(x, y));
        }
        tiles.push_back(quote(line));
        rooms.push_back('[' + ids + ']');
    }
    return "{\n"
           "      \"width\": " + num(d.width) + ",\n"
           "      \"height\": " + num(d.height) + ",\n"
           "      \"legend\": {\n"
           "        \" \": {\"type\": \"rock\", \"walkable\": false},\n"
           "        \"#\": {\"type\": \"wall\", \"walkable\": false},\n"
           "        \".\": {\"type\": \"room\", \"walkable\": true},\n"
           "        \":\": {\"type\": \"corridor\", \"walkable\": true},\n"
           "        \"~\": {\"type\": \"water\", \"walkable\": true}\n"
           "      },\n"
           "      \"tiles\": " + list(tiles, "      ") + ",\n"
           "      \"rooms\": " + list(rooms, "      ") + "\n"
           "    }";
}

// Floor cell a prop belongs to: the one in front of it when it hangs on a wall.
Point floorCell(const Dungeon& d, const Prop& p)
{
    const int x = static_cast<int>(std::floor(p.x)), y = static_cast<int>(std::floor(p.y));
    if (p.kind == PropKind::Web) // sits on a corner, on the left or on the right of its cell
        return {p.size < 0.f ? x - 1 : x, y};
    Point best{x, y};
    float nearest = 1e9f;
    for (int cy = y - 1; cy <= y + 1; ++cy)
        for (int cx = x - 1; cx <= x + 1; ++cx) {
            const float dx = p.x - static_cast<float>(cx) - 0.5f, dy = p.y - static_cast<float>(cy) - 0.5f;
            const float distance = dx * dx + dy * dy;
            if (d.isFloor(cx, cy) && distance < nearest) {
                nearest = distance;
                best = {cx, cy};
            }
        }
    return best;
}

// Which props stop the characters. One that would cut a part of the floor off is
// left out, so that a game can trust the whole dungeon to be reachable.
std::vector<bool> solidProps(const Dungeon& d)
{
    std::vector<bool> out, blocked(d.cells.size(), false);
    std::size_t open = static_cast<std::size_t>(std::count_if(d.cells.begin(), d.cells.end(), [](Cell c) { return c != Cell::Rock; }));
    const auto reachable = [&] {
        std::vector<bool> seen = blocked;
        std::vector<Point> queue;
        for (int i = 0; i < static_cast<int>(d.cells.size()) && queue.empty(); ++i)
            if (d.cells[static_cast<std::size_t>(i)] != Cell::Rock && !seen[static_cast<std::size_t>(i)]) {
                seen[static_cast<std::size_t>(i)] = true;
                queue.push_back({i % d.width, i / d.width});
            }
        for (std::size_t i = 0; i < queue.size(); ++i)
            for (const Point dir : Directions) {
                const Point n{queue[i].x + dir.x, queue[i].y + dir.y};
                if (d.isFloor(n.x, n.y) && !seen[d.index(n.x, n.y)]) {
                    seen[d.index(n.x, n.y)] = true;
                    queue.push_back(n);
                }
            }
        return queue.size();
    };
    for (const Prop& p : d.props) {
        bool solid = isSolid(p.kind);
        if (solid) {
            const Point c = floorCell(d, p);
            const std::size_t i = d.index(c.x, c.y);
            if (!blocked[i]) {
                blocked[i] = true;
                solid = reachable() == open - 1;
                if (solid)
                    --open;
                else
                    blocked[i] = false;
            }
        }
        out.push_back(solid);
    }
    return out;
}

std::string place(const Dungeon& d, Role role)
{
    for (const Room& r : d.rooms)
        if (r.role == role)
            return "{\"room\": " + num(r.id) + ", \"cell\": " + cell(r.center) + '}';
    return "null";
}

std::vector<std::string> roomList(const Dungeon& d)
{
    std::vector<std::string> out;
    for (const Room& r : d.rooms)
        out.push_back("{\"id\": " + num(r.id) + ", \"role\": " + quote(id(r.role)) + ", \"label\": " + quote(label(r.role)) + ", \"shape\": " + quote(id(r.shape))
            + ", \"bounds\": {\"x\": " + num(r.bounds.x) + ", \"y\": " + num(r.bounds.y) + ", \"width\": " + num(r.bounds.w) + ", \"height\": " + num(r.bounds.h)
            + "}, \"center\": " + cell(r.center) + ", \"area\": " + num(static_cast<int>(r.cells.size())) + '}');
    return out;
}

std::vector<std::string> corridorList(const Dungeon& d)
{
    std::vector<std::string> out;
    for (const Corridor& c : d.corridors)
        out.push_back("{\"id\": " + num(static_cast<int>(out.size())) + ", \"from\": " + num(c.from) + ", \"to\": " + num(c.to) + ", \"width\": " + num(c.width)
            + ", \"path\": " + cells(c.path) + '}');
    return out;
}

std::vector<std::string> doorList(const Dungeon& d)
{
    std::vector<std::string> out;
    for (const Door& door : d.doors) {
        const Point side = door.alongX ? Point{1, 0} : Point{0, 1}, through{side.y, side.x};
        std::vector<Point> opening;
        std::vector<int> rooms;
        for (int i = 0; i < door.span; ++i) {
            const Point p{door.pos.x + side.x * i, door.pos.y + side.y * i};
            opening.push_back(p);
            for (const int s : {-1, 1}) {
                const int room = d.roomAt(p.x + through.x * s, p.y + through.y * s);
                if (room >= 0 && std::find(rooms.begin(), rooms.end(), room) == rooms.end())
                    rooms.push_back(room);
            }
        }
        std::string ids;
        for (const int room : rooms)
            ids += (ids.empty() ? "" : ", ") + num(room);
        out.push_back("{\"id\": " + num(static_cast<int>(out.size())) + ", \"type\": " + quote(door.iron ? "iron" : "wood") + ", \"axis\": " + quote(door.alongX ? "x" : "y")
            + ", \"cells\": " + cells(opening) + ", \"rooms\": [" + ids + "]}");
    }
    return out;
}

std::vector<std::string> entityList(const Dungeon& d)
{
    std::vector<std::string> out;
    const std::vector<bool> solid = solidProps(d);
    for (const Prop& p : d.props) {
        const Point c = floorCell(d, p);
        out.push_back("{\"id\": " + num(static_cast<int>(out.size())) + ", \"type\": " + quote(id(p.kind)) + ", \"x\": " + num(p.x) + ", \"y\": " + num(p.y)
            + ", \"cell\": " + cell(c) + ", \"room\": " + roomId(d.roomAt(c.x, c.y)) + ", \"mount\": " + quote(onWall(p.kind) ? "wall" : "floor")
            + ", \"solid\": " + (solid[out.size()] ? "true" : "false") + ", \"size\": " + num(std::abs(p.size)) + ", \"mirrored\": " + (p.size < 0.f ? "true" : "false")
            + ", \"rotation\": " + num(p.angle * 57.29578f) + ", \"variant\": " + std::to_string(p.variant) + '}');
    }
    return out;
}

std::vector<std::string> lightList(const Dungeon& d)
{
    std::vector<std::string> out;
    for (const Light& l : d.lights) {
        // The tints go beyond 1: split them into a plain colour and its strength.
        const float intensity = std::max({l.r, l.g, l.b});
        std::string color = "#";
        for (const float channel : {l.r, l.g, l.b}) {
            const int v = static_cast<int>(std::lround(channel / intensity * 255.f));
            color += "0123456789abcdef"[v / 16];
            color += "0123456789abcdef"[v % 16];
        }
        out.push_back("{\"id\": " + num(static_cast<int>(out.size())) + ", \"type\": " + quote(id(l.kind)) + ", \"x\": " + num(l.x) + ", \"y\": " + num(l.y)
            + ", \"radius\": " + num(l.radius) + ", \"color\": " + quote(color) + ", \"intensity\": " + num(intensity) + '}');
    }
    return out;
}

} // namespace

std::string toJson(const Dungeon& d)
{
    const char* const in = "    ";
    return "{\n"
           "  \"format\": \"dungeon-map\",\n"
           "  \"version\": " + num(MapFormatVersion) + ",\n"
           "  \"base\": {\n"
           "    \"generator\": {\"name\": \"Dungeon-Generator\", \"version\": " + quote(DG_VERSION) + "},\n"
           "    \"name\": " + quote(d.name) + ",\n"
           "    \"seed\": {\"code\": " + quote(d.seed.code()) + ", \"algorithm\": " + quote(id(d.seed.algorithm)) + ", \"size\": " + quote(id(d.seed.size))
               + ", \"text\": " + quote(d.seed.text) + "},\n"
           "    \"entrance\": " + place(d, Role::Entrance) + ",\n"
           "    \"boss\": " + place(d, Role::Boss) + ",\n"
           "    \"grid\": " + grid(d) + ",\n"
           "    \"rooms\": " + list(roomList(d), in) + ",\n"
           "    \"corridors\": " + list(corridorList(d), in) + ",\n"
           "    \"doors\": " + list(doorList(d), in) + ",\n"
           "    \"entities\": " + list(entityList(d), in) + ",\n"
           "    \"lights\": " + list(lightList(d), in) + "\n"
           "  },\n"
           "  \"layers\": {}\n"
           "}\n";
}

void exportTo(const Dungeon& dungeon, const std::filesystem::path& file)
{
    std::error_code ec;
    if (std::filesystem::exists(file, ec))
        throw std::runtime_error("file already exists: " + file.string());
    std::ofstream out(file, std::ios::binary);
    out << toJson(dungeon);
    out.close();
    if (!out)
        throw std::runtime_error("cannot write " + file.string());
}

std::filesystem::path exportInto(const Dungeon& dungeon, const std::filesystem::path& directory)
{
    std::filesystem::create_directories(directory);
    std::string stem = dungeon.seed.code();
    for (char& c : stem)
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-'))
            c = '_';
    std::filesystem::path file = directory / (stem + ".json");
    for (int i = 2; std::filesystem::exists(file); ++i)
        file = directory / (stem + '_' + std::to_string(i) + ".json");
    exportTo(dungeon, file);
    return file;
}

} // namespace dg
