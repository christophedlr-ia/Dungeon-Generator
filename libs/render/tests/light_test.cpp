#include "dg/render/LightMap.hpp"

#include "check.hpp"
#include "sample.hpp"

#include <algorithm>
#include <cmath>

using namespace dg;

namespace {

Light torch(float x, float y, float radius = 6.f)
{
    Light l;
    l.x = x, l.y = y, l.radius = radius;
    return l;
}

// Red part of the light in the middle of a cell.
int at(const LightMap& m, int x, int y)
{
    return m.pixels()[(static_cast<std::size_t>(y * LightMap::Detail + 4) * static_cast<std::size_t>(m.width()) + static_cast<std::size_t>(x * LightMap::Detail + 4)) * 4];
}

} // namespace

int main()
{
    Map map = sampleMap();
    const LightMap dark(map);
    CHECK(dark.width() == 30 * 8 && dark.height() == 20 * 8);
    CHECK(at(dark, 7, 7) == at(dark, 0, 0));
    CHECK(at(LightMap(map, Daylight), 7, 7) > at(dark, 7, 7));

    LightMap m(map);
    m.takeChanges();
    m.set(5, torch(6.5f, 7.5f));
    CHECK(at(m, 6, 7) > at(m, 9, 7) && at(m, 9, 7) > at(dark, 9, 7));
    CHECK(at(m, 25, 12) == at(dark, 25, 12)); // out of reach
    CHECK(at(m, 14, 4) == at(dark, 14, 4));   // behind the wall
    const Rect changes = m.takeChanges();
    CHECK(changes.w > 0 && changes.w < m.width() && m.takeChanges().w == 0);
    // Nothing has changed out of the area which is announced.
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x) {
            const bool in = x >= changes.x && y >= changes.y && x < changes.x + changes.w && y < changes.y + changes.h;
            const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(m.width()) + static_cast<std::size_t>(x)) * 4;
            if (!in && m.pixels()[i] != dark.pixels()[i]) {
                CHECK(false);
                return 1;
            }
        }

    // Whatever the way to get there, the same lights make the same picture.
    const std::vector<Light> lights{torch(6.5f, 7.5f), torch(20.5f, 9.5f, 4.f), torch(15.5f, 8.5f, 9.f), torch(8.5f, 3.7f)};
    LightMap once(map), gradual(map);
    once.set(lights);
    gradual.set(9, torch(21.f, 12.f));
    gradual.set(0, torch(10.5f, 5.5f, 3.f));
    for (int i = 3; i >= 0; --i)
        gradual.set(i, lights[static_cast<std::size_t>(i)]);
    gradual.remove(9);
    gradual.remove(1234);
    CHECK(once.pixels() == gradual.pixels());
    gradual.clear();
    CHECK(gradual.pixels() == dark.pixels());

    // Same when a wall changes.
    map.cells[{9, 8}] = Cell::Rock;
    map.roomIds[{9, 8}] = -1;
    map.cells[{13, 9}] = Cell::Corridor;
    LightMap again(map);
    again.set(lights);
    CHECK(again.pixels() != once.pixels());
    once.refresh(map, {9, 8, 5, 2});
    CHECK(again.pixels() == once.pixels());

    // A wall shows the light of the floor at its foot.
    CHECK(std::abs(at(once, 6, 3) - at(once, 6, 4)) < 40 && at(once, 6, 3) > at(dark, 6, 3));

    // Nonsense does no harm.
    for (const Light& l : {torch(-50.f, -50.f), torch(0.f, 0.f), torch(1e9f, 2.f), torch(std::nanf(""), 2.f), torch(5.f, 5.f, -3.f), torch(5.f, 5.f, std::nanf(""))})
        once.set(99, l);
    once.remove(99);
    CHECK(again.pixels() == once.pixels());
    return failures ? 1 : 0;
}
