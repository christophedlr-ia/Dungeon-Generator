#pragma once

#include "dg/map/Map.hpp"

// A square room and a cave, joined by a corridor.
inline dg::Map sampleMap()
{
    using namespace dg;
    Map m;
    m.origin.code = "TEST";
    m.resize(30, 20);
    const auto addRoom = [&](Rect box, Shape shape, Role role) {
        Room r;
        r.id = static_cast<int>(m.rooms.size()) * 3 + 2; // not its position
        r.bounds = box, r.shape = shape, r.role = role;
        for (int y = box.y; y < box.y + box.h; ++y)
            for (int x = box.x; x < box.x + box.w; ++x) {
                r.cells.push_back({x, y});
                m.cells[{x, y}] = Cell::Room;
                m.roomIds[{x, y}] = static_cast<std::int16_t>(r.id);
                m.smoothness[{x, y}] = shape == Shape::Cave ? 2 : 0;
            }
        m.rooms.push_back(r);
    };
    addRoom({4, 4, 8, 7}, Shape::Rectangle, Role::Library);
    addRoom({18, 6, 8, 9}, Shape::Cave, Role::Grotto);
    m.water[{21, 10}] = m.water[{22, 10}] = 1;
    for (int x = 12; x < 18; ++x)
        m.cells[{x, 8}] = Cell::Corridor;
    m.doors.push_back({{12, 8}, 1, false, false, 0});
    return m;
}
