#pragma once

#include "dg/render/Draft.hpp"
#include "dg/scene/Effects.hpp"

#include <SFML/Graphics.hpp>

#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace dg {

// A map on screen. Each change only draws again what it concerns, so that
// objects can be moved around with the mouse.
//
// Props and lights are known by the numbers the caller gives them. After show(),
// these are their positions in the lists given to prepare().
class Scene {
public:
    Scene(); // throws std::runtime_error without shaders
    ~Scene();

    // Shows another map, all at once.
    void show(const Draft& draft);
    bool empty() const { return !m_light; }

    // Both add or replace.
    void setProp(int id, const Prop& prop);
    void setLight(int id, const Light& light);
    void removeProp(int id);
    void removeLight(int id);
    void setAmbient(Rgb ambient);
    // Some cells of the map have changed, or its doors. The map must still have
    // the same size.
    void refresh(const Map& map, const Rect& cells);

    sf::Vector2f size() const { return sf::Vector2f(m_ground.getSize()); } // in pixels
    float tile() const { return static_cast<float>(m_tile); }              // pixels per cell

    void update(float dt) { m_effects.update(dt); }
    // Through the view, in pixels of the map.
    void draw(sf::RenderTarget& target, const sf::View& view);
    // Embers and dark edges, over an area in screen pixels.
    void drawOverlay(sf::RenderTarget& target, const sf::FloatRect& area) const { m_effects.drawScreen(target, area); }

private:
    struct Sprites; // the sprites already painted
    struct Batch {
        int page;
        sf::VertexArray quads;
    };

    int m_tile = 0;
    sf::Texture m_ground, m_lightTexture;
    sf::RenderTexture m_canvas; // before the lighting
    sf::Shader m_shader;
    std::optional<LightMap> m_light;
    std::map<int, Light> m_lights;
    std::map<int, Prop> m_props;
    std::vector<Door> m_doors;
    std::unique_ptr<Sprites> m_sprites;
    std::vector<Batch> m_batches, m_glows;
    bool m_changed = false; // batches to build again
    bool m_groundChanged = false;
    Effects m_effects;

    void build();
};

} // namespace dg
