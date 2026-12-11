#pragma once

#include "dg/map/MapFile.hpp"

#include <filesystem>
#include <random>
#include <string>

// Two rooms, with ids which do not match their positions, and a corridor.
inline dg::Map sampleMap()
{
    using namespace dg;
    Map m;
    m.author = {"test", "1.2.3"};
    m.origin = {"BM-ABC", "partition", "medium", "ABC"};
    m.name = "L'Antre d'\"Azdûn\"";
    m.resize(14, 8);
    const auto addRoom = [&](int id, Rect box, Role role, Shape shape) {
        Room r;
        r.id = id, r.bounds = box, r.role = role, r.shape = shape;
        for (int y = box.y; y < box.y + box.h; ++y)
            for (int x = box.x; x < box.x + box.w; ++x) {
                r.cells.push_back({x, y});
                m.cells[{x, y}] = Cell::Room;
                m.roomIds[{x, y}] = static_cast<std::int16_t>(id);
                m.smoothness[{x, y}] = shape == Shape::Cave ? 2 : 0;
            }
        r.center = {box.x + box.w / 2, box.y + box.h / 2};
        r.degree = 1;
        m.rooms.push_back(r);
    };
    addRoom(3, {1, 1, 4, 5}, Role::Entrance, Shape::Rectangle);
    addRoom(7, {9, 2, 4, 4}, Role::Boss, Shape::Cave);
    m.rooms[1].key = "throne";
    m.rooms[1].name = "Le trône";
    m.water[{10, 3}] = 1;
    for (int x = 5; x < 9; ++x)
        m.cells[{x, 4}] = Cell::Corridor;
    m.corridors.push_back({3, 7, 1, {{3, 4}, {4, 4}, {5, 4}, {6, 4}, {7, 4}, {8, 4}, {9, 4}}, 2});
    m.doors.push_back({{5, 4}, 1, false, true, 4});
    return m;
}

// Own empty directory, removed at the end.
struct TempDir {
    std::filesystem::path path = std::filesystem::temp_directory_path() / ("dungeon-map-test-" + std::to_string(std::random_device{}()));
    TempDir()
    {
        std::filesystem::remove_all(path);
        std::filesystem::create_directories(path);
    }
    ~TempDir() { std::filesystem::remove_all(path); }
};

template <typename F>
bool fails(F&& f)
{
    try {
        f();
    } catch (const dg::MapError&) {
        return true;
    }
    return false;
}
