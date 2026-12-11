#include "dg/ui/Document.hpp"

#include "check.hpp"

#include <filesystem>
#include <fstream>

using namespace dg;

namespace {

Entity entity(const char* key, double x, double y)
{
    Entity e;
    e.key = key, e.type = "chest", e.x = x, e.y = y;
    return e;
}

Map sampleMap()
{
    Map m;
    m.origin.code = "TEST";
    m.resize(12, 10);
    Room r;
    r.id = 0;
    r.bounds = {2, 2, 6, 5};
    for (int y = 2; y < 7; ++y)
        for (int x = 2; x < 8; ++x) {
            r.cells.push_back({x, y});
            m.cells[{x, y}] = Cell::Room;
            m.roomIds[{x, y}] = 0;
        }
    m.rooms.push_back(r);
    return m;
}

} // namespace

int main()
{
    const auto path = std::filesystem::temp_directory_path() / "dungeon-ui-document-test.json";
    std::filesystem::remove(path);
    exportTo(sampleMap(), path);
    {
        Document d(path, "furniture", {"Test", "1"});
        CHECK(!d.changed() && !d.canUndo() && d.layer().entities.empty());
        d.undo();
        d.redo();

        const int a = d.add(entity("a", 3.5, 3.5)), b = d.add(entity("b", 5.5, 3.5));
        CHECK(a != b && d.changed());
        d.select(b);
        CHECK(d.selected() && d.selected()->key == "b");

        // A whole drag is undone at once.
        d.beginGesture();
        for (int i = 1; i <= 20; ++i) {
            Entity e = *d.layer().find(a);
            e.x = 3.5 + i * 0.1;
            e.id = 77; // ignored
            d.change(a, e);
        }
        d.endGesture();
        CHECK(d.layer().find(a)->x > 5.4 && !d.layer().find(77));
        d.undo();
        CHECK(d.layer().find(a)->x == 3.5 && d.layer().find(b));
        d.redo();
        CHECK(d.layer().find(a)->x > 5.4);
        d.undo();

        // Nothing to undo when nothing has happened.
        d.beginGesture();
        d.change(a, *d.layer().find(a));
        d.endGesture();
        CHECK(d.canRedo());

        d.undo(); // b is gone, hence not selected any more
        CHECK(!d.layer().find(b) && !d.selected());
        const int c = d.add(entity("c", 4.5, 4.5));
        CHECK(c != b && !d.canRedo()); // its id is not given again

        CHECK(d.pick(3.6, 3.5, 0.5) == a && d.pick(4.4, 4.4, 0.5) == c && !d.pick(10, 9, 0.5));
        const int above = d.add(entity("above", 3.5, 3.5));
        CHECK(d.pick(3.5, 3.5, 0.5) == above);
        d.select(above);
        d.remove(above);
        d.remove(1234);
        CHECK(!d.selected());

        // The anomalies follow the changes.
        CHECK(d.anomalies().empty());
        const int twin = d.add(entity("a", 5.5, 5.5));
        CHECK(!d.anomalies().empty());
        Entity renamed = *d.layer().find(twin);
        renamed.key = "other";
        d.change(twin, renamed);
        CHECK(d.anomalies().empty());
        d.undo();
        CHECK(!d.anomalies().empty());
        d.redo();

        // Another editor saves in the meantime.
        Document lights(path, "lighting", {"Other", "1"});
        lights.add(entity("torch", 2.5, 2.5));
        lights.save();
        d.save();
        CHECK(!d.changed() && d.canUndo());
        d.undo();
        CHECK(d.changed());
        d.redo();
        CHECK(!d.changed());
        CHECK(!d.file().layers.contains("lighting"));
        d.add(entity("unsaved", 6.5, 5.5));
        d.reloadOthers();
        CHECK(d.file().layers.contains("lighting") && d.changed() && d.layer().entities.size() == 4);
    }
    {
        const Document d(path, "furniture", {"Test", "1"});
        CHECK(d.layer().entities.size() == 3 && d.layer().author.name == "Test");
        CHECK(d.file().layers.contains("lighting"));
    }
    bool thrown = false;
    try {
        Document d(path, "not a layer!", {"Test", "1"});
    } catch (const MapError&) {
        thrown = true;
    }
    CHECK(thrown);
    std::filesystem::remove(path);
    return failures ? 1 : 0;
}
