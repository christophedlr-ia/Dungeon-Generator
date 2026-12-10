#pragma once

#include "gen/Generator.hpp"
#include "render/Baker.hpp"
#include "render/Effects.hpp"
#include "ui/Panel.hpp"
#include "ui/Theme.hpp"

#include <SFML/Graphics.hpp>

#include <filesystem>
#include <future>
#include <optional>
#include <string>

namespace dg {

class Application {
public:
    Application(const std::filesystem::path& executable, const std::string& seedCode);
    void run();

private:
    struct Result {
        Dungeon dungeon;
        BakedImage image;
    };

    Fonts m_fonts;
    sf::RenderWindow m_window;
    Panel m_panel;
    Effects m_effects;

    Seed m_wanted;                 // latest request
    bool m_pending = false;        // m_wanted is not being worked on yet
    std::future<Result> m_job;
    std::optional<Dungeon> m_dungeon;
    sf::Texture m_texture;
    float m_tile = 32.f;

    sf::View m_screenView, m_mapView;
    float m_zoom = 1.f;            // screen pixels per image pixel
    sf::Vector2f m_center;
    bool m_dragging = false;
    bool m_names = false;
    bool m_fullscreen = false;
    sf::Vector2i m_mouse;
    float m_veil = 1.f;            // 1 hides the map
    float m_time = 0.f;
    sf::String m_notice;           // shown at the bottom of the map
    float m_noticeEnd = 0.f;

    void createWindow();
    void handle(const sf::Event& event);
    void request(const Seed& seed);
    void update(float dt);
    void adopt(Result result);
    void draw();
    void drawLabels();
    void drawTooltip();
    void drawNotice();
    void exportMap();

    sf::FloatRect mapArea() const;
    float fitZoom() const;
    void recenter();
    void zoomAt(sf::Vector2i mouse, float factor);
    void updateMapView();
};

} // namespace dg
