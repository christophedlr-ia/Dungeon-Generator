#include "dg/map/Map.hpp"

#include <algorithm>
#include <iterator>

namespace dg {

namespace {

template <typename V>
auto find(V& items, int id)
{
    const auto it = std::find_if(items.begin(), items.end(), [&](const auto& item) { return item.id == id; });
    return it == items.end() ? nullptr : &*it;
}

template <typename T>
int fresh(const std::vector<T>& items, int& next)
{
    for (const T& item : items)
        next = std::max(next, item.id + 1);
    return next++;
}

} // namespace

void Map::resize(int width, int height)
{
    cells = {width, height, Cell::Rock};
    roomIds = {width, height, -1};
    smoothness = {width, height};
    water = {width, height};
    rooms.clear();
    corridors.clear();
    doors.clear();
    nextRoomId = nextCorridorId = nextDoorId = 0;
}

const Room* Map::findRoom(int id) const
{
    return find(rooms, id);
}

const Corridor* Map::findCorridor(int id) const
{
    return find(corridors, id);
}

const Door* Map::findDoor(int id) const
{
    return find(doors, id);
}

Room* Map::findRoom(int id)
{
    return find(rooms, id);
}

Corridor* Map::findCorridor(int id)
{
    return find(corridors, id);
}

Door* Map::findDoor(int id)
{
    return find(doors, id);
}

int Map::newRoomId()
{
    return fresh(rooms, nextRoomId);
}

int Map::newCorridorId()
{
    return fresh(corridors, nextCorridorId);
}

int Map::newDoorId()
{
    return fresh(doors, nextDoorId);
}

std::string Map::ascii() const
{
    std::string out;
    for (int y = 0; y < height(); ++y) {
        for (int x = 0; x < width(); ++x) {
            char c = ' ';
            if (at(x, y) == Cell::Corridor)
                c = ':';
            else if (at(x, y) == Cell::Room)
                c = water[{x, y}] ? '~' : '.';
            for (const Door& d : doors) {
                const int along = d.alongX ? x - d.pos.x : y - d.pos.y;
                const int across = d.alongX ? y - d.pos.y : x - d.pos.x;
                if (across == 0 && along >= 0 && along < d.span)
                    c = '+';
            }
            out += c;
        }
        out += '\n';
    }
    return out;
}

const char* id(Shape shape)
{
    static const char* const ids[] = {"rectangle", "octagon", "ellipse", "diamond", "cross", "corner", "tee", "ring", "composite", "cave", "polygon", "ragged"};
    static_assert(std::size(ids) == ShapeCount);
    return ids[static_cast<int>(shape)];
}

const char* id(Role role)
{
    static const char* const ids[] = {"entrance", "boss", "treasure", "hall", "crypt", "library", "ritual", "ossuary", "flooded", "guard", "grotto"};
    static_assert(std::size(ids) == RoleCount);
    return ids[static_cast<int>(role)];
}

const char* label(Shape shape)
{
    static const char* const names[] = {"rectangle", "octogone", "ellipse", "losange", "croix", "équerre", "té", "anneau", "composite", "caverne", "polygone", "irrégulière"};
    static_assert(std::size(names) == ShapeCount);
    return names[static_cast<int>(shape)];
}

const char* label(Role role)
{
    static const char* const names[] = {"Entrée", "Salle du trône maudit", "Trésor", "Grande salle", "Crypte", "Bibliothèque interdite",
        "Chambre rituelle", "Ossuaire", "Salle engloutie", "Salle de garde", "Grotte"};
    static_assert(std::size(names) == RoleCount);
    return names[static_cast<int>(role)];
}

} // namespace dg
