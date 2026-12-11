#pragma once

#include "dg/render/Noise.hpp"

#include <cstdint>
#include <vector>

namespace dg {

// Software painter over an RGBA image, whose colours are multiplied by their
// opacity. Coordinates are in cells, every shape is anti-aliased from its signed
// distance.
class Painter {
public:
    enum class Mode { Blend, Add };

    // (left, top) are the coordinates of the first pixel, in cells.
    Painter(std::vector<std::uint8_t>& pixels, int width, int height, int tile, Mode mode, int left = 0, int top = 0)
        : m_pixels(pixels), m_width(width), m_height(height), m_left(left * tile), m_top(top * tile), m_tile(static_cast<float>(tile)), m_mode(mode) {}

    // Visits the pixels around (x, y). `shade(dx, dy, color)` gets the offset
    // from the centre, in cells, sets the colour and returns the opacity.
    template <typename F>
    void area(float x, float y, float rx, float ry, F&& shade)
    {
        const int x0 = std::max(0, pixel(x - rx) - 1 - m_left), x1 = std::min(m_width - 1, pixel(x + rx) + 1 - m_left);
        const int y0 = std::max(0, pixel(y - ry) - 1 - m_top), y1 = std::min(m_height - 1, pixel(y + ry) + 1 - m_top);
        for (int py = y0; py <= y1; ++py)
            for (int px = x0; px <= x1; ++px) {
                Rgb c;
                const float dx = (static_cast<float>(px + m_left) + 0.5f) / m_tile - x, dy = (static_cast<float>(py + m_top) + 0.5f) / m_tile - y;
                const float a = shade(dx, dy, c);
                if (a > 0.f)
                    put(px, py, c, std::min(a, 1.f));
            }
    }

    void shadow(float x, float y, float rx, float ry, float strength = 0.55f)
    {
        area(x, y, rx, ry, [&](float dx, float dy, Rgb&) {
            const float d = std::hypot(dx / rx, dy / ry);
            return strength * (1.f - smoothstep(0.35f, 1.f, d));
        });
    }

    void ellipse(float x, float y, float rx, float ry, Rgb color, float alpha = 1.f)
    {
        area(x, y, rx, ry, [&](float dx, float dy, Rgb& c) {
            c = color * grain(x + dx, y + dy);
            return alpha * cover((std::hypot(dx / rx, dy / ry) - 1.f) * std::min(rx, ry));
        });
    }

    // Shaded dome, lit from the top left.
    void dome(float x, float y, float rx, float ry, Rgb color)
    {
        area(x, y, rx, ry, [&](float dx, float dy, Rgb& c) {
            const float nx = dx / rx, ny = dy / ry, d = std::hypot(nx, ny);
            const float z = std::sqrt(std::max(0.f, 1.f - d * d));
            c = color * ((0.45f + 0.75f * std::max(0.f, 0.65f * z - 0.4f * nx - 0.6f * ny)) * grain(x + dx, y + dy));
            return cover((d - 1.f) * std::min(rx, ry));
        });
    }

    // Bevelled, rotated box.
    void box(float x, float y, float hw, float hh, Rgb color, float round = 0.04f, float angle = 0.f, float bevel = 0.06f)
    {
        const float ca = std::cos(angle), sa = std::sin(angle), reach = std::hypot(hw, hh);
        area(x, y, reach, reach, [&](float dx, float dy, Rgb& c) {
            const float lx = dx * ca + dy * sa, ly = dy * ca - dx * sa;
            const float qx = std::abs(lx) - hw + round, qy = std::abs(ly) - hh + round;
            const float d = std::hypot(std::max(qx, 0.f), std::max(qy, 0.f)) + std::min(std::max(qx, qy), 0.f) - round;
            float k = grain(x + lx, y + ly);
            if (bevel > 0.f && d > -bevel) {
                const bool vertical = qx > qy;
                k *= (vertical ? lx : ly) < 0.f ? 1.3f : 0.6f;
            }
            c = color * k;
            return cover(d);
        });
    }

    void line(float x0, float y0, float x1, float y1, float thickness, Rgb color, float alpha = 1.f)
    {
        const float mx = (x0 + x1) / 2, my = (y0 + y1) / 2, vx = x1 - x0, vy = y1 - y0, len2 = vx * vx + vy * vy + 1e-9f;
        area(mx, my, std::abs(vx) / 2 + thickness, std::abs(vy) / 2 + thickness, [&](float dx, float dy, Rgb& c) {
            const float px = mx + dx - x0, py = my + dy - y0;
            const float t = std::clamp((px * vx + py * vy) / len2, 0.f, 1.f);
            c = color * (m_mode == Mode::Add ? 1.f : grain(mx + dx, my + dy));
            return alpha * cover(std::hypot(px - vx * t, py - vy * t) - thickness / 2);
        });
    }

    void ring(float x, float y, float radius, float thickness, Rgb color, float alpha = 1.f)
    {
        area(x, y, radius + thickness, radius + thickness, [&](float dx, float dy, Rgb& c) {
            c = color;
            return alpha * cover(std::abs(std::hypot(dx, dy) - radius) - thickness / 2);
        });
    }

    void glow(float x, float y, float radius, Rgb color, float alpha)
    {
        area(x, y, radius, radius, [&](float dx, float dy, Rgb& c) {
            const float t = std::max(0.f, 1.f - std::hypot(dx, dy) / radius);
            c = color;
            return alpha * t * t;
        });
    }

    float cover(float distance) const { return std::clamp(0.5f - distance * m_tile, 0.f, 1.f); }
    float grain(float x, float y) const { return 0.82f + 0.36f * noise(x * m_tile * 0.6f, y * m_tile * 0.6f, 77u); }

private:
    std::vector<std::uint8_t>& m_pixels;
    int m_width, m_height, m_left, m_top;
    float m_tile;
    Mode m_mode;

    int pixel(float cells) const { return static_cast<int>(std::floor(cells * m_tile)); }

    void put(int px, int py, Rgb c, float a)
    {
        std::uint8_t* p = &m_pixels[(static_cast<std::size_t>(py) * static_cast<std::size_t>(m_width) + static_cast<std::size_t>(px)) * 4];
        const float keep = m_mode == Mode::Add ? 1.f : 1.f - a;
        // What is merely added lets everything through.
        const float in[4] = {c.r, c.g, c.b, m_mode == Mode::Add ? 0.f : 1.f};
        for (int i = 0; i < 4; ++i)
            p[i] = static_cast<std::uint8_t>(std::clamp(static_cast<float>(p[i]) * keep + in[i] * 255.f * a, 0.f, 255.f));
    }
};

} // namespace dg
