#pragma once

#include "dg/map/Decor.hpp"
#include "dg/map/Map.hpp"
#include "dg/render/Noise.hpp"

#include <cstdint>
#include <map>
#include <vector>

namespace dg {

// Where no flame shines.
constexpr Rgb Darkness{0.23f, 0.24f, 0.34f};
// Flat lighting, for the maps without any light.
constexpr Rgb Daylight{0.80f, 0.80f, 0.82f};

// Light received by each part of the map. Walls stop it. Changing a light only
// works out again what lies around it.
class LightMap {
public:
    static constexpr int Detail = 8;       // samples per cell
    static constexpr float Range = 4.f;    // brightest value

    explicit LightMap(const Map& map, Rgb ambient = Darkness);

    void setAmbient(Rgb ambient);
    // Adds or replaces a light.
    void set(int id, const Light& light);
    // Same, for many of them at once.
    void set(const std::vector<Light>& lights);
    void remove(int id);
    void clear();
    // Some cells of the map have changed. It must still have the same size.
    void refresh(const Map& map, const Rect& cells);

    int width() const { return m_width; }   // in samples
    int height() const { return m_height; }
    // RGBA; each colour c stands for a light of Range * (c / 255)^2, since the eye
    // tells the dark tones apart better.
    const std::vector<std::uint8_t>& pixels() const { return m_pixels; }
    // Samples which have changed since the last call; empty when none has.
    Rect takeChanges();

private:
    struct Patch {
        Rgb color;
        Rect area;               // in samples
        std::vector<float> glow; // row by row
        Light light;
    };

    int m_width, m_height;
    Rgb m_ambient;
    Grid<std::uint8_t> m_floor;  // of the cells
    Grid<std::uint8_t> m_solid;  // of the samples
    Grid<std::uint8_t> m_foot;   // rows down to the floor whose light a wall gets
    std::map<int, Patch> m_patches;
    std::vector<std::uint8_t> m_pixels;
    Rect m_changes;

    void readWalls(const Map& map, const Rect& cells);
    Patch cast(const Light& light) const;
    bool visible(float x0, float y0, float x1, float y1) const;
    void compose(Rect area);
};

} // namespace dg
