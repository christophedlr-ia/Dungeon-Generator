#pragma once

#include "dg/render/Sprite.hpp"

#include <SFML/Graphics.hpp>

#include <memory>
#include <vector>

namespace dg {

// Packs many sprites into a few textures, so that they are drawn all at once.
class Atlas {
public:
    struct Place {
        int page = -1; // -1 for an empty sprite
        sf::IntRect rect;
        sf::Vector2i offset; // of its top left corner, from the place of the object
    };

    Place add(const Sprite& sprite);
    void clear() { m_pages.clear(); }
    // To call before drawing.
    void finish();
    const sf::Texture& texture(int page) const { return m_pages[static_cast<std::size_t>(page)]->texture; }

private:
    static constexpr int Side = 2048;
    static constexpr int Gap = 4; // keeps the sprites from showing on each other when zoomed out

    struct Page {
        sf::Texture texture;
        int x = Gap, y = Gap, row = 0;
        bool changed = true;
    };
    std::vector<std::unique_ptr<Page>> m_pages;
};

} // namespace dg
