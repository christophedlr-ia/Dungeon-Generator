#include "dg/ui/Camera.hpp"

#include "check.hpp"

#include <cmath>

using namespace dg;

namespace {

bool near(sf::Vector2f a, sf::Vector2f b)
{
    return std::abs(a.x - b.x) < 0.01f && std::abs(a.y - b.y) < 0.01f;
}

} // namespace

int main()
{
    Camera c;
    c.setArea({{200.f, 0.f}, {800.f, 600.f}}, {1000.f, 600.f});
    c.setMap({1600.f, 600.f});
    CHECK(std::abs(c.zoom() - 0.5f) < 1e-5f); // the whole map fits
    CHECK(near(c.toMap({600.f, 300.f}), {800.f, 300.f}));
    CHECK(near(c.toScreen({0.f, 300.f}), {200.f, 300.f}));
    CHECK(near(c.view().getCenter(), {800.f, 300.f}) && near(c.view().getViewport().position, {0.2f, 0.f}));

    // Goes on fitting while the window is resized.
    c.setArea({{200.f, 0.f}, {1600.f, 600.f}}, {1800.f, 600.f});
    CHECK(std::abs(c.zoom() - 1.f) < 1e-5f);

    // The point under the mouse does not move.
    const sf::Vector2f mouse{700.f, 250.f}, before = c.toMap(mouse);
    c.zoomAt(mouse, 1.4f);
    CHECK(near(c.toMap(mouse), before) && c.zoom() > 1.3f);
    CHECK(near(c.toMap(c.toScreen({123.f, 456.f})), {123.f, 456.f}));

    const float zoom = c.zoom();
    c.setArea({{200.f, 0.f}, {800.f, 600.f}}, {1000.f, 600.f});
    CHECK(c.zoom() == zoom);

    const sf::Vector2f point = c.toMap({500.f, 300.f});
    c.pan({40.f, 10.f});
    CHECK(near(c.toMap({540.f, 310.f}), point));

    c.pan({1e6f, -1e6f}); // never loses the map
    CHECK(near(c.view().getCenter(), {0.f, 600.f}));
    c.zoomAt(mouse, 1e6f);
    CHECK(c.zoom() <= 2.5f);
    c.zoomAt(mouse, 1e-6f);
    CHECK(c.zoom() > 0.1f);
    c.recenter();
    CHECK(near(c.view().getCenter(), {800.f, 300.f}) && std::abs(c.zoom() - 0.5f) < 1e-5f);

    // The map grows to the left, and gets half as many pixels per cell.
    c.changeMap({1000.f, 400.f}, 0.5f, {200.f, 100.f});
    CHECK(near(c.view().getCenter(), {500.f, 200.f}) && std::abs(c.zoom() - 0.8f) < 1e-5f); // still whole
    c.setMap({1600.f, 600.f});
    c.zoomAt(mouse, 1.5f);
    const sf::Vector2f spot = c.toMap({450.f, 250.f});
    c.changeMap({1000.f, 400.f}, 0.5f, {200.f, 100.f});
    CHECK(near(c.toScreen(spot * 0.5f + sf::Vector2f{200.f, 100.f}), {450.f, 250.f}));

    // A tiny map, shown larger than the usual limit.
    c.setMap({100.f, 100.f});
    c.zoomAt(mouse, 2.f);
    CHECK(c.zoom() > 2.5f);
    return failures ? 1 : 0;
}
