#pragma once

#include "dg/map/Anomaly.hpp"
#include "dg/map/MapFile.hpp"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace dg {

// A map opened by an editor, which only changes one layer of it. Knows nothing
// about the window.
class Document {
public:
    // Throws MapError, notably when this layer makes no sense: saving would
    // lose it.
    Document(std::filesystem::path path, std::string layer, Author author);

    const std::filesystem::path& path() const { return m_path; }
    const MapFile& file() const { return m_file; }
    const Map& map() const { return m_file.map; }
    const Layer& layer() const { return m_file.layers.find(m_name)->second; }

    // --- Changes: each of them can be undone ----------------------------------
    int add(Entity entity); // returns its id
    void remove(int id);
    // The id of the entity stays the same.
    void change(int id, const Entity& entity);
    // From now on, and until it ends, all the changes are undone at once:
    // dragging an object makes many of them.
    void beginGesture();
    void endGesture();

    bool canUndo() const { return !m_past.empty(); }
    bool canRedo() const { return !m_future.empty(); }
    void undo();
    void redo();

    // --- Selection ------------------------------------------------------------
    void select(std::optional<int> id);
    // Null when nothing is selected.
    const Entity* selected() const;
    // The closest entity, no further than `reach` cells.
    std::optional<int> pick(double x, double y, double reach) const;

    // --- Anomalies of the layer -----------------------------------------------
    const std::vector<Anomaly>& anomalies() const;

    // --- File -----------------------------------------------------------------
    bool changed() const; // since it was last saved
    void save();
    // Reads again what the other editors have saved since.
    void reloadOthers();

private:
    std::filesystem::path m_path;
    std::string m_name;
    Author m_author;
    MapFile m_file;
    Layer m_saved;
    std::vector<Layer> m_past, m_future;
    std::optional<int> m_selected;
    bool m_gesture = false, m_recorded = false; // this gesture is in m_past
    mutable std::optional<std::vector<Anomaly>> m_anomalies;

    Layer& edit() { return m_file.layers.find(m_name)->second; }
    void record();
    void travel(std::vector<Layer>& from, std::vector<Layer>& to);
};

} // namespace dg
