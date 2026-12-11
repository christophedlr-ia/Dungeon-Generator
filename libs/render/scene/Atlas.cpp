#include "Atlas.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace dg {

Atlas::Place Atlas::add(const Sprite& sprite)
{
    if (sprite.width == 0)
        return {};
    // Huge sprites get a page of their own.
    const int side = std::max({Side, sprite.width + 2 * Gap, sprite.height + 2 * Gap});
    const auto fits = [&](Page& page) {
        const int size = static_cast<int>(page.texture.getSize().x);
        if (page.x + sprite.width + Gap > size)
            page.x = Gap, page.y += page.row + Gap, page.row = 0;
        return page.x + sprite.width + Gap <= size && page.y + sprite.height + Gap <= size;
    };
    if (m_pages.empty() || !fits(*m_pages.back())) {
        auto page = std::make_unique<Page>();
        const auto size = static_cast<unsigned>(side);
        if (!page->texture.resize({size, size}))
            throw std::runtime_error("cannot create a texture");
        page->texture.update(std::vector<std::uint8_t>(static_cast<std::size_t>(size) * size * 4, 0).data());
        page->texture.setSmooth(true);
        m_pages.push_back(std::move(page));
    }
    Page& page = *m_pages.back();
    const Place place{static_cast<int>(m_pages.size()) - 1, {{page.x, page.y}, {sprite.width, sprite.height}}, {sprite.left, sprite.top}};
    page.texture.update(sprite.rgba.data(), sf::Vector2u(place.rect.size), sf::Vector2u(place.rect.position));
    page.x += sprite.width + Gap;
    page.row = std::max(page.row, sprite.height);
    page.changed = true;
    return place;
}

void Atlas::finish()
{
    for (const auto& page : m_pages)
        if (std::exchange(page->changed, false))
            (void)page->texture.generateMipmap(); // only a matter of quality when zoomed out
}

} // namespace dg
