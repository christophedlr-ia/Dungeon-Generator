#include "dg/render/Ground.hpp"

#include "check.hpp"
#include "sample.hpp"

#include <algorithm>

using namespace dg;

namespace {

constexpr int Tile = 16;

// Whether the part shows the same as the whole.
bool matches(const GroundImage& whole, const GroundImage& part)
{
    for (int y = 0; y < part.height; ++y) {
        const auto row = [&](const GroundImage& image, int px, int py) { return image.rgba.begin() + (static_cast<std::ptrdiff_t>(py) * image.width + px) * 4; };
        const auto a = row(part, 0, y);
        if (!std::equal(a, a + part.width * 4, row(whole, part.cells.x * Tile, part.cells.y * Tile + y)))
            return false;
    }
    return part.rgba.size() == static_cast<std::size_t>(part.width) * static_cast<std::size_t>(part.height) * 4;
}

} // namespace

int main()
{
    Map map = sampleMap();
    const GroundImage whole = bakeGround(map, Tile);
    CHECK(whole.width == 30 * Tile && whole.height == 20 * Tile && whole.tile == Tile);
    CHECK(bakeGround(map, Tile).rgba == whole.rgba);

    const auto depth = [&](int x, int y) { return whole.rgba[(static_cast<std::size_t>(y * Tile + Tile / 2) * static_cast<std::size_t>(whole.width) + static_cast<std::size_t>(x * Tile + Tile / 2)) * 4 + 3]; };
    CHECK(depth(7, 7) == 0 && depth(14, 8) == 0); // floors are not in the rock
    CHECK(depth(0, 0) == 255 && depth(29, 19) == 255);
    CHECK(depth(3, 7) > 0 && depth(3, 7) < 255);

    // A part is the same as the whole, even across the sides of the map.
    for (const Rect cells : {Rect{0, 0, 30, 20}, Rect{10, 6, 3, 4}, Rect{17, 5, 1, 1}, Rect{20, 9, 6, 8}, Rect{0, 0, 2, 2}, Rect{27, 17, 3, 3}})
        CHECK(matches(whole, bakeGround(map, Tile, cells)));
    const GroundImage corner = bakeGround(map, Tile, {-5, -5, 8, 8});
    CHECK(corner.cells == Rect{0, 0, 3, 3} && matches(whole, corner));
    CHECK(bakeGround(map, Tile, {50, 50, 4, 4}).rgba.empty());

    // A change does not show further than two cells away.
    map.cells[{8, 12}] = Cell::Corridor;
    const GroundImage changed = bakeGround(map, Tile);
    const Rect near{6, 10, 5, 5};
    bool inside = false, outside = false;
    for (int y = 0; y < whole.height; ++y)
        for (int x = 0; x < whole.width; ++x) {
            const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(whole.width) + static_cast<std::size_t>(x)) * 4;
            if (std::equal(whole.rgba.begin() + static_cast<std::ptrdiff_t>(i), whole.rgba.begin() + static_cast<std::ptrdiff_t>(i) + 4, changed.rgba.begin() + static_cast<std::ptrdiff_t>(i)))
                continue;
            const int cx = x / Tile, cy = y / Tile;
            const bool close = cx >= near.x && cy >= near.y && cx < near.x + near.w && cy < near.y + near.h;
            (close ? inside : outside) = true;
        }
    CHECK(inside && !outside);

    // Changed by hand, the map keeps its looks, so that only the cells which
    // have changed need drawing again.
    Map edited = map;
    edited.origin.code += '*';
    CHECK(bakeGround(edited, Tile).rgba == changed.rgba);
    return failures ? 1 : 0;
}
