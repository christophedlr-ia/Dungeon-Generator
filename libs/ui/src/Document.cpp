#include "dg/ui/Document.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace dg {

namespace {
constexpr std::size_t MaxPast = 200;
} // namespace

Document::Document(std::filesystem::path path, std::string layer, Author author)
    : m_path(std::move(path)), m_name(std::move(layer)), m_author(std::move(author)), m_file(readMap(m_path))
{
    if (!isLayerName(m_name))
        throw MapError("wrong name of layer: " + m_name);
    if (const auto it = m_file.unreadable.find(m_name); it != m_file.unreadable.end())
        throw MapError("the layer \"" + m_name + "\" makes no sense: " + it->second);
    m_file.layers.try_emplace(m_name);
    m_saved = this->layer();
}

// --- Changes ---------------------------------------------------------------------

void Document::record()
{
    m_anomalies.reset();
    if (m_gesture && m_recorded)
        return;
    m_recorded = true;
    m_past.push_back(layer());
    if (m_past.size() > MaxPast)
        m_past.erase(m_past.begin());
    m_future.clear();
}

int Document::add(Entity entity)
{
    record();
    return edit().add(std::move(entity));
}

void Document::remove(int id)
{
    if (!layer().find(id))
        return;
    record();
    edit().remove(id);
    if (m_selected == id)
        m_selected.reset();
}

void Document::change(int id, const Entity& entity)
{
    const Entity* current = layer().find(id);
    Entity next = entity;
    next.id = id;
    if (!current || *current == next)
        return;
    record();
    *edit().find(id) = std::move(next);
}

void Document::beginGesture()
{
    m_gesture = true;
    m_recorded = false;
}

void Document::endGesture()
{
    m_gesture = false;
}

void Document::travel(std::vector<Layer>& from, std::vector<Layer>& to)
{
    if (from.empty())
        return;
    endGesture();
    m_anomalies.reset();
    to.push_back(layer());
    // An id is never given twice, not even after its entity has been undone:
    // another layer may already refer to it.
    const int next = layer().nextId;
    edit() = std::move(from.back());
    from.pop_back();
    edit().nextId = std::max(edit().nextId, next);
    if (m_selected && !layer().find(*m_selected))
        m_selected.reset();
}

void Document::undo()
{
    travel(m_past, m_future);
}

void Document::redo()
{
    travel(m_future, m_past);
}

// --- Selection -------------------------------------------------------------------

void Document::select(std::optional<int> id)
{
    m_selected = id && layer().find(*id) ? id : std::nullopt;
}

const Entity* Document::selected() const
{
    return m_selected ? layer().find(*m_selected) : nullptr;
}

std::optional<int> Document::pick(double x, double y, double reach) const
{
    std::optional<int> found;
    double closest = reach;
    for (const Entity& e : layer().entities)
        // The last ones are drawn above the others.
        if (const double distance = std::hypot(e.x - x, e.y - y); distance <= closest) {
            closest = distance;
            found = e.id;
        }
    return found;
}

// --- Anomalies -------------------------------------------------------------------

const std::vector<Anomaly>& Document::anomalies() const
{
    if (!m_anomalies)
        m_anomalies = findAnomalies(m_file, m_name);
    return *m_anomalies;
}

// --- File ------------------------------------------------------------------------

bool Document::changed() const
{
    Layer saved = m_saved;
    saved.nextId = layer().nextId; // not worth saving on its own
    return !(saved == layer());
}

void Document::save()
{
    Layer next = layer();
    next.author = m_author;
    saveLayer(m_path, m_name, next);
    edit() = std::move(next);
    m_saved = layer();
}

void Document::reloadOthers()
{
    MapFile fresh = readMap(m_path);
    fresh.layers.insert_or_assign(m_name, layer());
    fresh.unreadable.erase(m_name);
    m_file = std::move(fresh);
    m_anomalies.reset();
}

} // namespace dg
