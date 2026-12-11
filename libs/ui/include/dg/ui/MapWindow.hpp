#pragma once

#include "dg/scene/Scene.hpp"
#include "dg/ui/Camera.hpp"
#include "dg/ui/Theme.hpp"

#include <SFML/Graphics.hpp>

#include <filesystem>
#include <optional>
#include <string>

namespace dg {

// Window which shows a map next to a side panel. Deals with the camera (wheel,
// dragging, R), the full screen (F11), the veil and the notices; each program
// derives its own from it.
class MapWindow {
public:
    virtual ~MapWindow() = default;
    MapWindow(const MapWindow&) = delete;
    MapWindow& operator=(const MapWindow&) = delete;
    void run();

protected:
    MapWindow(const std::filesystem::path& executable, std::string title); // UTF-8

    // --- For the programs to fill in ------------------------------------------
    // Returns true when the event was used: the window then ignores it. Mouse
    // moves and releases always come here.
    virtual bool handle(const sf::Event& event) = 0;
    virtual void update(float dt) = 0;
    // Over the map, in pixels of the window; not while it is veiled.
    virtual void drawOverMap(sf::RenderTarget&) {}
    virtual void drawPanel(sf::RenderTarget& target, float height) = 0;
    // Whether the window may close: the place to speak of unsaved changes.
    virtual bool mayClose() { return true; }

    // --- For the programs to use ----------------------------------------------
    const Fonts& fonts() const { return m_fonts; }
    Scene& scene() { return m_scene; }
    const Camera& camera() const { return m_camera; }
    // Replaces the map.
    void show(const Draft& draft);
    // The same map, which has grown or shrunk: the view stays where it is.
    // `shift` is where its former corner is now, in cells.
    void show(const Draft& draft, sf::Vector2f shift);
    void recenter() { m_camera.recenter(); }
    // Hides the map little by little, then shows it again.
    void setBusy(bool busy) { m_busy = busy; }
    bool veiled() const { return m_veil >= 1.f; }
    // Short message at the bottom of the map.
    void notify(const std::string& text);

    sf::Vector2f mouse() const { return sf::Vector2f(m_mouse); }
    bool mouseOnMap() const { return !m_dragging && m_camera.area().contains(mouse()); }
    // Where the mouse is on the map, in cells.
    sf::Vector2f mouseCell() const { return m_camera.toMap(mouse()) / m_scene.tile(); }
    // Position on screen of a point of the map, in cells.
    sf::Vector2f onScreen(sf::Vector2f cells) const { return m_camera.toScreen(cells * m_scene.tile()); }
    float time() const { return m_time; }

private:
    std::string m_title;
    Fonts m_fonts;
    sf::RenderWindow m_window;
    Scene m_scene;
    Camera m_camera;
    sf::View m_screen;
    sf::Vector2i m_mouse;
    bool m_dragging = false, m_fullscreen = false, m_busy = false;
    float m_veil = 1.f; // 1 hides the map
    float m_time = 0.f;
    std::string m_notice;
    float m_noticeEnd = 0.f;

    void createWindow();
    void resize(sf::Vector2u size);
    void process(const sf::Event& event);
    void draw();
    void drawVeil();
    void drawNotice();
};

} // namespace dg
