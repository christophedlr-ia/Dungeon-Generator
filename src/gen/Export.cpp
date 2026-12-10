#include "gen/Export.hpp"

#include <algorithm>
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

} // namespace

// The props and the lights only serve the rendering: furnishing the dungeon is up
// to the generators which come next.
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
           "    \"doors\": " + list(doorList(d), in) + "\n"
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
