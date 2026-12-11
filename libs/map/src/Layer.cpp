#include "dg/map/Layer.hpp"

#include "dg/map/MapFile.hpp"

#include <algorithm>
#include <limits>

namespace dg {

namespace {

// Takes the members out one by one: whatever is left is unknown.
class Members {
public:
    Members(const Json& json, const char* what) : m_left(json), m_what(what)
    {
        if (!json.is_object())
            throw MapError(std::string(what) + " is not an object");
    }

    // Absent and null are the same.
    template <typename T>
    bool take(const char* name, T& value)
    {
        const Json json = pull(name);
        if (json.is_null())
            return false;
        value = convert<T>(json, name);
        return true;
    }

    template <typename T>
    void take(const char* name, std::optional<T>& value)
    {
        if (T found{}; take(name, found))
            value = std::move(found);
    }

    template <typename T>
    void need(const char* name, T& value)
    {
        if (!take(name, value))
            throw MapError(std::string(m_what) + " without \"" + name + '"');
    }

    Json object(const char* name)
    {
        Json json = pull(name);
        if (json.is_null())
            return Json::object();
        if (!json.is_object())
            wrong(name);
        return json;
    }

    Json pull(const char* name)
    {
        const auto it = m_left.find(name);
        if (it == m_left.end())
            return nullptr;
        Json out = std::move(*it);
        m_left.erase(it);
        return out;
    }

    Json rest() { return std::move(m_left); }

    [[noreturn]] void wrong(const char* name) const { throw MapError(std::string(m_what) + " with a wrong \"" + name + '"'); }

private:
    Json m_left;
    const char* m_what;

    template <typename T>
    T convert(const Json& json, const char* name) const
    {
        bool ok = false;
        if constexpr (std::is_same_v<T, std::string>)
            ok = json.is_string();
        else if constexpr (std::is_same_v<T, bool>)
            ok = json.is_boolean();
        else if constexpr (std::is_same_v<T, int>)
            ok = json.is_number_integer() && json >= std::numeric_limits<int>::min() && json <= std::numeric_limits<int>::max();
        else
            ok = json.is_number();
        if (!ok)
            wrong(name);
        return json.get<T>();
    }
};

Author author(const Json& json)
{
    Members m(json, "generator");
    Author out;
    m.need("name", out.name);
    m.need("version", out.version);
    return out;
}

Entity entity(const Json& json)
{
    Members m(json, "entity");
    Entity e;
    m.need("id", e.id);
    m.need("type", e.type);
    m.need("x", e.x);
    m.need("y", e.y);
    m.take("key", e.key);
    m.take("name", e.name);
    m.take("room", e.room);
    m.take("solid", e.solid);
    m.take("size", e.size);
    m.take("rotation", e.rotation);
    if (const Json cell = m.pull("cell"); !cell.is_null()) {
        const auto coordinate = [](const Json& j) { return j.is_number_integer() && j >= 0 && j <= 1000000; };
        if (!cell.is_array() || cell.size() != 2 || !coordinate(cell[0]) || !coordinate(cell[1]))
            m.wrong("cell");
        e.cell = Point{cell[0].get<int>(), cell[1].get<int>()};
    }
    if (const Json source = m.pull("source"); !source.is_null()) {
        Members s(source, "source");
        e.source.emplace();
        s.need("layer", e.source->layer);
        s.need("id", e.source->id);
    }
    e.properties = m.object("properties");
    e.extra = m.rest();
    return e;
}

Json toJson(const Entity& e)
{
    Json out;
    out["id"] = e.id;
    if (!e.key.empty())
        out["key"] = e.key;
    if (!e.name.empty())
        out["name"] = e.name;
    out["type"] = e.type;
    out["x"] = e.x;
    out["y"] = e.y;
    if (e.cell)
        out["cell"] = {e.cell->x, e.cell->y};
    if (e.room)
        out["room"] = *e.room;
    if (e.solid)
        out["solid"] = *e.solid;
    if (e.size)
        out["size"] = *e.size;
    if (e.rotation)
        out["rotation"] = *e.rotation;
    if (e.source)
        out["source"] = {{"layer", e.source->layer}, {"id", e.source->id}};
    if (!e.properties.empty())
        out["properties"] = e.properties;
    for (const auto& [name, value] : e.extra.items())
        out[name] = value;
    return out;
}

} // namespace

int Layer::add(Entity entity)
{
    entity.id = nextId++;
    entities.push_back(std::move(entity));
    return entities.back().id;
}

bool Layer::remove(int id)
{
    return std::erase_if(entities, [&](const Entity& e) { return e.id == id; }) > 0;
}

Entity* Layer::find(int id)
{
    const auto it = std::find_if(entities.begin(), entities.end(), [&](const Entity& e) { return e.id == id; });
    return it == entities.end() ? nullptr : &*it;
}

const Entity* Layer::find(int id) const
{
    const auto it = std::find_if(entities.begin(), entities.end(), [&](const Entity& e) { return e.id == id; });
    return it == entities.end() ? nullptr : &*it;
}

bool isLayerName(std::string_view name)
{
    bool dash = true; // a name neither starts nor ends with a separator
    for (const char c : name) {
        const bool separator = c == '-' || c == '.';
        if (separator ? dash : !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')))
            return false;
        dash = separator;
    }
    return !dash;
}

Json toJson(const Layer& layer)
{
    Json out;
    out["generator"] = {{"name", layer.author.name}, {"version", layer.author.version}};
    if (!layer.seed.empty())
        out["seed"] = layer.seed;
    out["nextId"] = layer.nextId;
    out["entities"] = Json::array();
    for (const Entity& e : layer.entities)
        out["entities"].push_back(toJson(e));
    if (!layer.annotations.empty())
        out["annotations"] = layer.annotations;
    if (!layer.data.is_null())
        out["data"] = layer.data;
    for (const auto& [name, value] : layer.extra.items())
        out[name] = value;
    return out;
}

Layer layerFromJson(const Json& json)
{
    Members m(json, "layer");
    Layer out;
    out.author = author(m.object("generator"));
    m.take("seed", out.seed);
    m.take("nextId", out.nextId);
    if (const Json entities = m.pull("entities"); !entities.is_null()) {
        if (!entities.is_array())
            m.wrong("entities");
        for (const Json& e : entities)
            out.entities.push_back(entity(e));
    }
    for (const Entity& e : out.entities) {
        if (e.id < 0 || e.id == std::numeric_limits<int>::max())
            throw MapError("entity with a wrong \"id\"");
        out.nextId = std::max(out.nextId, e.id + 1);
    }
    out.annotations = m.object("annotations");
    for (const auto& [name, elements] : out.annotations.items()) {
        if (!elements.is_object())
            m.wrong("annotations");
        for (const auto& [key, value] : elements.items())
            if (!value.is_object() || key.empty() || key.size() > 9 || key.find_first_not_of("0123456789") != std::string::npos)
                m.wrong("annotations");
    }
    out.data = m.pull("data");
    out.extra = m.rest();
    return out;
}

} // namespace dg
