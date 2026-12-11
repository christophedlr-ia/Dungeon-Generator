#include "dg/map/MapFile.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <optional>

namespace dg {

namespace {

constexpr int MaxSide = 4096;

// --- Writing --------------------------------------------------------------------

// Easy to read and to compare: lists get one element per line.
std::string inlined(const Json& json)
{
    if (!json.is_structured())
        return json.dump();
    const bool array = json.is_array();
    // Long rows of numbers take less room.
    const bool tight = array && json.size() > 8 && json[0].is_number();
    std::string out;
    for (const auto& item : json.items()) {
        if (!out.empty())
            out += tight ? "," : ", ";
        out += (array ? "" : Json(item.key()).dump() + ": ") + inlined(item.value());
    }
    return array ? '[' + out + ']' : '{' + out + '}';
}

std::string pretty(const Json& json, const std::string& indent = "")
{
    if (!json.is_structured() || json.empty())
        return inlined(json);
    const bool array = json.is_array();
    const std::string line = inlined(json);
    if (line.size() <= 120 && !(array && json[0].is_structured()))
        return line;
    std::string out;
    for (const auto& item : json.items()) {
        out += (out.empty() ? "\n" : ",\n") + indent + "  ";
        out += array ? inlined(item.value()) : Json(item.key()).dump() + ": " + pretty(item.value(), indent + "  ");
    }
    out += '\n' + indent;
    return array ? '[' + out + ']' : '{' + out + '}';
}

char tile(const Map& m, int x, int y)
{
    switch (m.at(x, y)) {
    case Cell::Corridor: return m.water[{x, y}] ? '=' : ':';
    case Cell::Room: return m.water[{x, y}] ? '~' : '.';
    case Cell::Rock: break;
    }
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            if (m.isFloor(x + dx, y + dy))
                return '#';
    return ' ';
}

Json toArray(Point p)
{
    return {p.x, p.y};
}

Json toArray(const std::vector<Point>& points)
{
    Json out = Json::array();
    for (const Point p : points)
        out.push_back(toArray(p));
    return out;
}

Json gridJson(const Map& m)
{
    Json tiles = Json::array(), rooms = Json::array(), smoothness = Json::array();
    bool floodedCorridors = false;
    for (int y = 0; y < m.height(); ++y) {
        std::string line, smooth;
        Json ids = Json::array();
        for (int x = 0; x < m.width(); ++x) {
            line += tile(m, x, y);
            floodedCorridors = floodedCorridors || line.back() == '=';
            ids.push_back(m.roomAt(x, y));
            smooth += static_cast<char>('0' + m.smoothness[{x, y}]);
        }
        tiles.push_back(line);
        rooms.push_back(std::move(ids));
        smoothness.push_back(smooth);
    }
    Json legend;
    const auto explain = [&](const char* c, const char* type, bool walkable) { legend[c] = {{"type", type}, {"walkable", walkable}}; };
    explain(" ", "rock", false);
    explain("#", "wall", false);
    explain(".", "room", true);
    explain(":", "corridor", true);
    explain("~", "water", true);
    // Only in the maps which have some, so that the others stay as they were.
    if (floodedCorridors) {
        explain("=", "water", true);
        legend["="]["floor"] = "corridor";
    }

    Json out;
    out["width"] = m.width();
    out["height"] = m.height();
    out["legend"] = std::move(legend);
    out["tiles"] = std::move(tiles);
    out["rooms"] = std::move(rooms);
    out["smoothness"] = std::move(smoothness);
    return out;
}

Json place(const Map& m, Role role)
{
    for (const Room& r : m.rooms)
        if (r.role == role)
            return {{"room", r.id}, {"cell", toArray(r.center)}};
    return nullptr;
}

Json roomList(const Map& m)
{
    Json out = Json::array();
    for (const Room& r : m.rooms) {
        Json room;
        room["id"] = r.id;
        if (!r.key.empty())
            room["key"] = r.key;
        if (!r.name.empty())
            room["name"] = r.name;
        room["role"] = id(r.role);
        room["label"] = label(r.role);
        room["shape"] = id(r.shape);
        room["bounds"] = {{"x", r.bounds.x}, {"y", r.bounds.y}, {"width", r.bounds.w}, {"height", r.bounds.h}};
        room["center"] = toArray(r.center);
        room["area"] = r.cells.size();
        out.push_back(std::move(room));
    }
    return out;
}

Json corridorList(const Map& m)
{
    Json out = Json::array();
    const auto end = [](int room) { return room < 0 ? Json(nullptr) : Json(room); };
    for (const Corridor& c : m.corridors)
        out.push_back({{"id", c.id}, {"from", end(c.from)}, {"to", end(c.to)}, {"width", c.width}, {"path", toArray(c.path)}});
    return out;
}

Json doorList(const Map& m)
{
    Json out = Json::array();
    for (const Door& door : m.doors) {
        const Point side = door.alongX ? Point{1, 0} : Point{0, 1}, through{side.y, side.x};
        std::vector<Point> opening;
        std::vector<int> rooms;
        for (int i = 0; i < door.span; ++i) {
            const Point p{door.pos.x + side.x * i, door.pos.y + side.y * i};
            opening.push_back(p);
            for (const int s : {-1, 1}) {
                const int room = m.roomAt(p.x + through.x * s, p.y + through.y * s);
                if (room >= 0 && std::find(rooms.begin(), rooms.end(), room) == rooms.end())
                    rooms.push_back(room);
            }
        }
        out.push_back({{"id", door.id}, {"type", door.iron ? "iron" : "wood"}, {"axis", door.alongX ? "x" : "y"}, {"cells", toArray(opening)},
            {"rooms", rooms}});
    }
    return out;
}

// --- Reading --------------------------------------------------------------------

void require(bool ok, const std::string& what)
{
    if (!ok)
        throw MapError(what);
}

int integer(const Json& json, int least, int most, const char* what)
{
    require(json.is_number_integer() && json >= least && json <= most, std::string("wrong ") + what);
    return json.get<int>();
}

int number(const Json& json)
{
    return integer(json, 0, std::numeric_limits<std::int16_t>::max(), "id");
}

// Cells always lie on the map: nobody has to check it again.
Point cellOf(const Json& json, const Map& m)
{
    require(json.is_array() && json.size() == 2, "wrong cell");
    return {integer(json[0], 0, m.width() - 1, "cell"), integer(json[1], 0, m.height() - 1, "cell")};
}

std::string optionalText(const Json& json, const char* name)
{
    return json.contains(name) ? json.at(name).get<std::string>() : std::string();
}

// Unknown values come from newer versions: take the plainest one instead.
template <typename E>
E fromId(const std::string& text, int count, E fallback)
{
    for (int i = 0; i < count; ++i)
        if (text == id(static_cast<E>(i)))
            return static_cast<E>(i);
    return fallback;
}

void readGrid(const Json& json, Map& m)
{
    const int w = integer(json.at("width"), 1, MaxSide, "width"), h = integer(json.at("height"), 1, MaxSide, "height");
    m.resize(w, h);

    struct Tile {
        bool known = false;
        Cell cell = Cell::Rock;
        bool water = false;
    };
    std::array<Tile, 256> legend{};
    for (const auto& [key, value] : json.at("legend").items()) {
        require(key.size() == 1, "wrong legend");
        const auto type = value.at("type").get<std::string>();
        Tile& t = legend[static_cast<std::uint8_t>(key[0])];
        t.known = true;
        t.water = type == "water";
        const bool corridor = value.contains("floor") && value.at("floor") == "corridor";
        if ((type == "room" || t.water) && !corridor)
            t.cell = Cell::Room;
        else if (type == "corridor" || corridor || value.at("walkable").get<bool>())
            t.cell = Cell::Corridor;
    }

    const auto rows = [&](const char* name) -> const Json& {
        const Json& out = json.at(name);
        require(out.is_array() && out.size() == static_cast<std::size_t>(h), std::string("wrong number of rows in ") + name);
        return out;
    };
    const auto line = [&](const Json& row, const char* name) {
        auto out = row.get<std::string>();
        require(out.size() == static_cast<std::size_t>(w), std::string("wrong row in ") + name);
        return out;
    };
    const Json &tiles = rows("tiles"), &rooms = rows("rooms");
    for (int y = 0; y < h; ++y) {
        const auto row = static_cast<std::size_t>(y);
        const std::string text = line(tiles[row], "tiles");
        require(rooms[row].is_array() && rooms[row].size() == text.size(), "wrong row in rooms");
        for (int x = 0; x < w; ++x) {
            const auto column = static_cast<std::size_t>(x);
            const Tile& t = legend[static_cast<std::uint8_t>(text[column])];
            require(t.known, "tile missing from the legend");
            m.cells[{x, y}] = t.cell;
            m.water[{x, y}] = t.water;
            m.roomIds[{x, y}] = static_cast<std::int16_t>(integer(rooms[row][column], -1, std::numeric_limits<std::int16_t>::max(), "room"));
        }
    }
    if (json.contains("smoothness")) { // missing from the first files
        const Json& smoothness = rows("smoothness");
        for (int y = 0; y < h; ++y) {
            const std::string text = line(smoothness[static_cast<std::size_t>(y)], "smoothness");
            for (int x = 0; x < w; ++x) {
                const char c = text[static_cast<std::size_t>(x)];
                require(c >= '0' && c <= '2', "wrong smoothness");
                m.smoothness[{x, y}] = static_cast<std::uint8_t>(c - '0');
            }
        }
    }
}

void readRooms(const Json& json, Map& m)
{
    std::map<int, std::vector<Point>> cells;
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x)
            if (const int room = m.roomAt(x, y); room >= 0)
                cells[room].push_back({x, y});
    for (const Json& j : json) {
        Room r;
        r.id = number(j.at("id"));
        require(!m.findRoom(r.id), "two rooms with the same id");
        r.key = optionalText(j, "key");
        r.name = optionalText(j, "name");
        r.role = fromId(j.at("role").get<std::string>(), RoleCount, Role::Hall);
        r.shape = fromId(j.at("shape").get<std::string>(), ShapeCount, Shape::Rectangle);
        r.center = cellOf(j.at("center"), m);
        require(cells.contains(r.id), "room without any cell");
        r.cells = std::move(cells[r.id]);
        cells.erase(r.id);
        Point first = r.cells.front(), last = first;
        for (const Point p : r.cells) {
            first = {std::min(first.x, p.x), std::min(first.y, p.y)};
            last = {std::max(last.x, p.x), std::max(last.y, p.y)};
        }
        r.bounds = {first.x, first.y, last.x - first.x + 1, last.y - first.y + 1};
        m.rooms.push_back(std::move(r));
    }
    require(cells.empty(), "cells of a room which does not exist");
}

void readCorridors(const Json& json, Map& m)
{
    const auto end = [](const Json& room) { return room.is_null() ? -1 : number(room); };
    for (const Json& j : json) {
        Corridor c;
        c.id = number(j.at("id"));
        c.from = end(j.at("from"));
        c.to = end(j.at("to"));
        c.width = integer(j.at("width"), 1, MaxSide, "width");
        for (const Json& p : j.at("path"))
            c.path.push_back(cellOf(p, m));
        require(!c.path.empty(), "corridor without path");
        for (Room& r : m.rooms)
            r.degree += (r.id == c.from) + (r.id == c.to);
        m.corridors.push_back(std::move(c));
    }
}

void readDoors(const Json& json, Map& m)
{
    for (const Json& j : json) {
        Door d;
        d.id = number(j.at("id"));
        const Json& cells = j.at("cells");
        require(cells.is_array() && !cells.empty(), "door without any cell");
        for (const Json& c : cells)
            cellOf(c, m);
        d.pos = cellOf(cells[0], m);
        d.span = static_cast<int>(cells.size());
        d.alongX = j.at("axis").get<std::string>() == "x";
        d.iron = j.at("type").get<std::string>() == "iron";
        m.doors.push_back(d);
    }
}

Map readBase(const Json& base)
{
    Map m;
    const Json& generator = base.at("generator");
    m.author = {generator.at("name").get<std::string>(), generator.at("version").get<std::string>()};
    const Json& seed = base.at("seed");
    const auto text = [&](const char* name) { return seed.at(name).get<std::string>(); };
    m.origin = {text("code"), text("algorithm"), text("size"), text("text")};
    m.name = base.at("name").get<std::string>();
    readGrid(base.at("grid"), m);
    readRooms(base.at("rooms"), m);
    readCorridors(base.at("corridors"), m);
    readDoors(base.at("doors"), m);
    return m;
}

Json parse(std::string_view text)
{
    Json json = Json::parse(text, nullptr, false);
    require(!json.is_discarded(), "not a JSON file");
    require(json.is_object() && json.contains("format") && json["format"] == "dungeon-map", "not a dungeon-map file");
    require(json.contains("version") && json["version"].is_number_integer() && json.contains("layers") && json["layers"].is_object() && json.contains("base"),
        "incomplete dungeon-map file");
    require(json["version"] == MapFormatVersion, "unknown version of the dungeon-map format: " + json["version"].dump());
    return json;
}

// --- Files ----------------------------------------------------------------------

std::string contents(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    std::string out{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    require(in.is_open() && !in.bad(), "cannot read " + file.string());
    return out;
}

void write(const std::filesystem::path& file, const std::string& text)
{
    std::ofstream out(file, std::ios::binary);
    out << text;
    out.close();
    require(out.good(), "cannot write " + file.string());
}

// Writes next to the file, then swaps both at once.
void replace(const std::filesystem::path& link, const std::string& text)
{
    const std::filesystem::path file = std::filesystem::canonical(link);
    std::filesystem::path draft = file;
    draft += ".tmp";
    try {
        write(draft, text);
        std::filesystem::permissions(draft, std::filesystem::status(file).permissions());
        std::filesystem::rename(draft, file);
    } catch (const std::exception& e) {
        std::error_code ignored;
        std::filesystem::remove(draft, ignored);
        throw MapError(e.what());
    }
}

// No layer stands for its removal.
void setLayer(const std::filesystem::path& file, std::string_view name, const std::optional<Json>& layer)
{
    require(isLayerName(name), "wrong name of layer: " + std::string(name));
    Json json = parse(contents(file));
    if (layer)
        json["layers"][std::string(name)] = *layer;
    else
        json["layers"].erase(std::string(name));
    replace(file, pretty(json) + '\n');
}

} // namespace

std::string toJson(const Map& m)
{
    Json base;
    base["generator"] = {{"name", m.author.name}, {"version", m.author.version}};
    base["name"] = m.name;
    base["seed"] = {{"code", m.origin.code}, {"algorithm", m.origin.algorithm}, {"size", m.origin.size}, {"text", m.origin.text}};
    base["entrance"] = place(m, Role::Entrance);
    base["boss"] = place(m, Role::Boss);
    base["grid"] = gridJson(m);
    base["rooms"] = roomList(m);
    base["corridors"] = corridorList(m);
    base["doors"] = doorList(m);

    Json out;
    out["format"] = "dungeon-map";
    out["version"] = MapFormatVersion;
    out["base"] = std::move(base);
    out["layers"] = Json::object();
    return pretty(out) + '\n';
}

void exportTo(const Map& map, const std::filesystem::path& file)
{
    std::error_code ec;
    require(!std::filesystem::exists(file, ec), "file already exists: " + file.string());
    write(file, toJson(map));
}

std::filesystem::path exportInto(const Map& map, const std::filesystem::path& directory)
{
    std::filesystem::create_directories(directory);
    std::string stem = map.origin.code;
    for (char& c : stem)
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-'))
            c = '_';
    std::filesystem::path file = directory / (stem + ".json");
    for (int i = 2; std::filesystem::exists(file); ++i)
        file = directory / (stem + '_' + std::to_string(i) + ".json");
    exportTo(map, file);
    return file;
}

MapFile parseMap(std::string_view text)
{
    const Json json = parse(text);
    MapFile out;
    try {
        out.map = readBase(json["base"]);
    } catch (const Json::exception& e) {
        throw MapError(std::string("wrong map: ") + e.what());
    }
    for (const auto& [name, layer] : json["layers"].items()) {
        try {
            out.layers[name] = layerFromJson(layer);
        } catch (const std::exception& e) {
            out.layers.erase(name);
            out.unreadable[name] = e.what();
        }
    }
    return out;
}

MapFile readMap(const std::filesystem::path& file)
{
    return parseMap(contents(file));
}

void saveLayer(const std::filesystem::path& file, std::string_view name, const Layer& layer)
{
    setLayer(file, name, toJson(layer));
}

void removeLayer(const std::filesystem::path& file, std::string_view name)
{
    setLayer(file, name, std::nullopt);
}

} // namespace dg
