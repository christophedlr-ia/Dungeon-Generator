#include "dg/map/Anomaly.hpp"

#include "dg/map/Edit.hpp"

#include <algorithm>
#include <cstdlib>
#include <map>

namespace dg {

namespace {

using Kind = Anomaly::Kind;
using Target = Anomaly::Target;

std::string inQuotes(std::string_view text)
{
    return "« " + std::string(text) + " »";
}

std::string cellName(Point p)
{
    return '(' + std::to_string(p.x) + ", " + std::to_string(p.y) + ')';
}

void checkSource(const MapFile& file, const Entity& e, std::vector<Anomaly>& out)
{
    const Source& source = *e.source;
    const std::string object = "L'objet n° " + std::to_string(source.id);
    const std::string layer = "la couche " + inQuotes(source.layer);
    std::string reason;
    if (file.unreadable.contains(source.layer))
        reason = object + " est introuvable : " + layer + " est illisible.";
    else if (const auto it = file.layers.find(source.layer); it == file.layers.end())
        reason = object + " est introuvable : " + layer + " n'existe pas.";
    else if (!it->second.find(source.id))
        reason = object + " n'existe plus dans " + layer + '.';
    if (!reason.empty())
        out.push_back({Kind::MissingSource, Target::Entity, e.id, reason});
}

} // namespace

std::vector<Anomaly> findAnomalies(const MapFile& file, std::string_view name)
{
    std::vector<Anomaly> out;
    const auto found = file.layers.find(name);
    if (found == file.layers.end())
        return out;
    const Layer& layer = found->second;
    const Map& map = file.map;

    std::map<int, int> ids;
    std::map<std::string, int> keys;
    for (const Entity& e : layer.entities) {
        ++ids[e.id];
        if (!e.key.empty())
            ++keys[e.key];
    }

    for (const Entity& e : layer.entities) {
        const auto report = [&](Kind kind, std::string reason) { out.push_back({kind, Target::Entity, e.id, std::move(reason)}); };
        if (ids[e.id] > 1)
            report(Kind::DuplicateId, "Plusieurs objets portent le numéro " + std::to_string(e.id) + '.');
        if (!e.key.empty() && keys[e.key] > 1)
            report(Kind::DuplicateKey, "Plusieurs objets portent l'identifiant " + inQuotes(e.key) + '.');
        // Written so that NaN is outside.
        if (!(e.x >= 0 && e.y >= 0 && e.x <= map.width() && e.y <= map.height()))
            report(Kind::OutsideMap, "L'objet est en dehors de la carte.");
        if (e.cell && !map.isFloor(e.cell->x, e.cell->y))
            report(Kind::NotFloor, "La case " + cellName(*e.cell) + " n'est pas un sol.");
        if (e.room && !map.findRoom(*e.room))
            report(Kind::MissingRoom, "La salle n° " + std::to_string(*e.room) + " n'existe pas.");
        if (e.source)
            checkSource(file, e, out);
    }

    const auto checkElements = [&](const char* group, Target target, const char* what, auto&& exists) {
        const auto it = layer.annotations.find(group);
        if (it == layer.annotations.end())
            return;
        for (const auto& [key, value] : it->items()) {
            const int id = std::stoi(key);
            if (!exists(id))
                out.push_back({Kind::MissingElement, target, id, std::string(what) + " n° " + key + " n'existe pas."});
        }
    };
    checkElements("rooms", Target::Room, "La salle", [&](int id) { return map.findRoom(id) != nullptr; });
    checkElements("corridors", Target::Corridor, "Le couloir", [&](int id) { return map.findCorridor(id) != nullptr; });
    checkElements("doors", Target::Door, "La porte", [&](int id) { return map.findDoor(id) != nullptr; });
    return out;
}

namespace {

Rect boxOf(const std::vector<Point>& cells)
{
    Rect out;
    for (const Point p : cells)
        out = around(out, {p.x, p.y, 1, 1});
    return out;
}

void splitRooms(const Map& map, std::vector<Anomaly>& out)
{
    Grid<std::uint8_t> seen(map.width(), map.height());
    for (const Room& room : map.rooms) {
        std::vector<std::vector<Point>> pieces;
        for (const Point start : room.cells) {
            if (seen[start])
                continue;
            std::vector<Point> piece{start};
            seen[start] = 1;
            for (std::size_t i = 0; i < piece.size(); ++i)
                for (const Point d : Directions) {
                    const Point q{piece[i].x + d.x, piece[i].y + d.y};
                    if (map.roomAt(q.x, q.y) == room.id && !seen[q]) {
                        seen[q] = 1;
                        piece.push_back(q);
                    }
                }
            pieces.push_back(std::move(piece));
        }
        if (pieces.size() < 2)
            continue;
        // The largest piece is the room: the others are what stands apart.
        std::sort(pieces.begin(), pieces.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
        Rect apart;
        for (std::size_t i = 1; i < pieces.size(); ++i)
            apart = around(apart, boxOf(pieces[i]));
        out.push_back({Anomaly::Kind::SplitRoom, Anomaly::Target::Room, room.id,
            "La salle n° " + std::to_string(room.id) + " est coupée en " + std::to_string(pieces.size()) + " morceaux sans passage entre eux.", apart});
    }
}

void strayCells(const Map& map, std::vector<Anomaly>& out)
{
    std::vector<Point> homeless, inRoom;
    for (int y = 0; y < map.height(); ++y)
        for (int x = 0; x < map.width(); ++x) {
            const int room = map.roomAt(x, y);
            if (map.at(x, y) == Cell::Room && (room < 0 || !map.findRoom(room)))
                homeless.push_back({x, y});
            else if (map.at(x, y) != Cell::Room && room >= 0)
                inRoom.push_back({x, y});
        }
    if (!homeless.empty())
        out.push_back({Anomaly::Kind::StrayCell, Anomaly::Target::Cells, -1,
            std::to_string(homeless.size()) + " case(s) de salle n'appartiennent à aucune salle.", boxOf(homeless)});
    if (!inRoom.empty())
        out.push_back({Anomaly::Kind::StrayCell, Anomaly::Target::Cells, -1,
            std::to_string(inRoom.size()) + " case(s) de couloir ou de roche sont rattachées à une salle.", boxOf(inRoom)});
}

void doors(const Map& map, std::vector<Anomaly>& out)
{
    std::map<std::pair<int, int>, int> owner;
    for (const Door& door : map.doors) {
        const std::string name = "La porte n° " + std::to_string(door.id);
        const std::vector<Point> cells = cellsOf(door);
        const auto rock = std::count_if(cells.begin(), cells.end(), [&](Point p) { return !map.isFloor(p.x, p.y); });
        const auto report = [&](Anomaly::Kind kind, std::string reason) {
            out.push_back({kind, Anomaly::Target::Door, door.id, std::move(reason), boundsOf(door)});
        };
        if (rock > 0)
            report(Anomaly::Kind::DoorInRock, name + (rock == static_cast<long>(cells.size()) ? " est dans la roche." : " est en partie dans la roche."));
        const Point side = door.alongX ? Point{1, 0} : Point{0, 1};
        const Point before{door.pos.x - side.x, door.pos.y - side.y}, after{cells.back().x + side.x, cells.back().y + side.y};
        if (rock == 0 && (map.isFloor(before.x, before.y) || map.isFloor(after.x, after.y)))
            report(Anomaly::Kind::OpenDoor, name + " ne ferme aucun passage : un sol la borde au lieu d'un mur.");
        for (const Point p : cells) {
            const auto [it, added] = owner.try_emplace({p.x, p.y}, door.id);
            if (!added) {
                report(Anomaly::Kind::DoorsOverlap, name + " chevauche la porte n° " + std::to_string(it->second) + '.');
                break;
            }
        }
    }
}

void corridors(const Map& map, std::vector<Anomaly>& out)
{
    for (const Corridor& c : map.corridors) {
        const std::string name = "Le couloir n° " + std::to_string(c.id);
        const auto report = [&](Anomaly::Kind kind, std::string reason, Rect area) {
            out.push_back({kind, Anomaly::Target::Corridor, c.id, std::move(reason), area});
        };
        for (const int end : {c.from, c.to})
            if (end >= 0 && !map.findRoom(end)) {
                report(Anomaly::Kind::MissingRoom, name + " mène à la salle n° " + std::to_string(end) + ", qui n'existe pas.", boxOf(c.path));
                break;
            }
        for (std::size_t i = 1; i < c.path.size(); ++i) {
            const Point a = c.path[i - 1], b = c.path[i];
            if (std::abs(a.x - b.x) + std::abs(a.y - b.y) > 1) {
                report(Anomaly::Kind::BrokenCorridor, name + " est interrompu entre " + cellName(a) + " et " + cellName(b) + '.', boxOf({a, b}));
                break;
            }
        }
        std::vector<Point> rock;
        for (const Point p : c.path)
            if (!map.isFloor(p.x, p.y))
                rock.push_back(p);
        if (!rock.empty())
            report(Anomaly::Kind::CorridorInRock, name + " passe dans la roche en " + cellName(rock.front()) + '.', boxOf(rock));
    }
}

} // namespace

std::vector<Anomaly> findMapAnomalies(const Map& map)
{
    std::vector<Anomaly> out;
    splitRooms(map, out);
    strayCells(map, out);
    doors(map, out);
    corridors(map, out);
    return out;
}

} // namespace dg
