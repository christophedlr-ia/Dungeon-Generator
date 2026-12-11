#include "dg/map/Anomaly.hpp"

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

} // namespace dg
