#include "dg/scene/Scene.hpp"

#include "Atlas.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <tuple>
#include <utility>

namespace dg {

namespace {

const char* const VertexShader = R"(
varying vec2 place;
void main()
{
    place = gl_Vertex.xy;
    gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
    gl_TexCoord[0] = gl_TextureMatrix[0] * gl_MultiTexCoord0;
}
)";

// Same as the encoding of LightMap. The alpha of the canvas is the depth in the
// rock; a soft shoulder keeps the flames from burning the picture out.
const char* const FragmentShader = R"(
uniform sampler2D canvas, light;
uniform vec2 size;
uniform float range;
uniform vec3 deep;
varying vec2 place;
vec3 tone(vec3 v)
{
    return mix(v, 0.7 + 0.3 * (1.0 - exp(-(v - 0.7) / 0.3)), step(0.7, v));
}
void main()
{
    vec4 c = texture2D(canvas, gl_TexCoord[0].xy);
    vec3 l = texture2D(light, place / size).rgb;
    gl_FragColor = vec4(tone(mix(c.rgb * l * l * range, deep, c.a)), 1.0);
}
)";

// Colours are already multiplied by their opacity, and the depth of the canvas
// stays as it is.
const sf::BlendMode OverGround(sf::BlendMode::Factor::One, sf::BlendMode::Factor::OneMinusSrcAlpha, sf::BlendMode::Equation::Add,
    sf::BlendMode::Factor::Zero, sf::BlendMode::Factor::One, sf::BlendMode::Equation::Add);
const sf::BlendMode Glowing(sf::BlendMode::Factor::One, sf::BlendMode::Factor::One);

sf::Color color(Rgb c, std::uint8_t alpha)
{
    const auto byte = [](float v) { return static_cast<std::uint8_t>(v * 255.f + 0.5f); };
    return {byte(c.r), byte(c.g), byte(c.b), alpha};
}

void appendQuad(sf::VertexArray& quads, sf::Vector2f position, const sf::IntRect& rect)
{
    const sf::Vector2f size(rect.size), from(rect.position);
    const auto corner = [&](float x, float y) {
        const sf::Vector2f offset{size.x * x, size.y * y};
        return sf::Vertex{position + offset, sf::Color::White, from + offset};
    };
    for (const sf::Vertex& v : {corner(0, 0), corner(1, 0), corner(1, 1), corner(0, 0), corner(1, 1), corner(0, 1)})
        quads.append(v);
}

void drawBatches(sf::RenderTarget& target, const auto& batches, const Atlas& atlas, const sf::BlendMode& mode)
{
    for (const auto& batch : batches) {
        sf::RenderStates states(mode);
        states.texture = &atlas.texture(batch.page);
        target.draw(batch.quads, states);
    }
}

} // namespace

struct Scene::Sprites {
    using Look = std::tuple<PropKind, float, float, std::uint32_t>;
    struct Pair {
        Atlas::Place sprite, glow;
    };
    Atlas atlas;
    std::map<Look, Pair> props;
    std::vector<Atlas::Place> doors;
    // Doors look the same wherever they have the same place and kind.
    using DoorLook = std::tuple<int, int, int, bool, bool>;
    std::map<DoorLook, Atlas::Place> doorLooks;

    static DoorLook lookOf(const Door& d) { return {d.pos.x, d.pos.y, d.span, d.alongX, d.iron}; }

    static Look lookOf(const Prop& looks) { return {looks.kind, looks.size, looks.angle, looks.variant}; }

    // Paints it unless it is already there.
    const Pair& get(const Prop& prop, int tile)
    {
        const Prop looks = looksOf(prop);
        const auto [it, added] = props.try_emplace(lookOf(looks));
        if (added)
            it->second = {atlas.add(paintSprite(looks, tile)), atlas.add(paintGlow(looks, tile))};
        return it->second;
    }
};

Scene::Scene() : m_sprites(std::make_unique<Sprites>())
{
    if (!sf::Shader::isAvailable() || !m_shader.loadFromMemory(VertexShader, FragmentShader))
        throw std::runtime_error("this graphics card has no shaders");
    m_shader.setUniform("canvas", sf::Shader::CurrentTexture);
    m_shader.setUniform("light", m_lightTexture);
    m_shader.setUniform("range", LightMap::Range);
    m_shader.setUniform("deep", sf::Glsl::Vec3(Void.r, Void.g, Void.b));
}

Scene::~Scene() = default;

void Scene::show(const Draft& draft)
{
    const sf::Vector2u size{static_cast<unsigned>(draft.ground.width), static_cast<unsigned>(draft.ground.height)};
    const sf::Vector2u samples{static_cast<unsigned>(draft.light.width()), static_cast<unsigned>(draft.light.height())};
    if (!m_ground.resize(size) || !m_lightTexture.resize(samples))
        throw std::runtime_error("this map is too large for the graphics card");
    m_ground.setSmooth(true);
    m_lightTexture.setSmooth(true);
    m_ground.update(draft.ground.rgba.data());
    m_tile = draft.tile;
    m_light = draft.light;
    m_light->takeChanges();
    m_lightTexture.update(m_light->pixels().data());

    m_sprites = std::make_unique<Sprites>();
    m_doors = draft.doors;
    for (std::size_t i = 0; i < draft.doorSprites.size(); ++i) {
        const auto [it, added] = m_sprites->doorLooks.try_emplace(Sprites::lookOf(draft.doors[i]));
        if (added)
            it->second = m_sprites->atlas.add(draft.doorSprites[i]);
        m_sprites->doors.push_back(it->second);
    }
    m_props.clear();
    for (std::size_t i = 0; i < draft.props.size(); ++i) {
        const DraftProp& p = draft.props[i];
        m_props[static_cast<int>(i)] = p.prop;
        const auto [it, added] = m_sprites->props.try_emplace(Sprites::lookOf(looksOf(p.prop)));
        if (added)
            it->second = {m_sprites->atlas.add(p.sprite), m_sprites->atlas.add(p.glow)};
    }
    m_lights.clear();
    for (std::size_t i = 0; i < draft.lights.size(); ++i)
        m_lights[static_cast<int>(i)] = draft.lights[i];
    m_changed = m_groundChanged = true;
}

void Scene::setProp(int id, const Prop& prop)
{
    m_props[id] = prop;
    m_changed = true;
}

void Scene::removeProp(int id)
{
    m_props.erase(id);
    m_changed = true;
}

void Scene::setLight(int id, const Light& light)
{
    m_lights[id] = light;
    if (m_light)
        m_light->set(id, light);
}

void Scene::removeLight(int id)
{
    m_lights.erase(id);
    if (m_light)
        m_light->remove(id);
}

void Scene::setAmbient(Rgb ambient)
{
    if (m_light)
        m_light->setAmbient(ambient);
}

void Scene::refresh(const Map& map, const Rect& cells)
{
    if (!m_light || map.width() * m_tile != static_cast<int>(m_ground.getSize().x) || map.height() * m_tile != static_cast<int>(m_ground.getSize().y))
        throw std::logic_error("another map must be shown first");
    const GroundImage image = bakeGround(map, m_tile, {cells.x - 2, cells.y - 2, cells.w + 4, cells.h + 4});
    if (image.width > 0 && image.height > 0)
        m_ground.update(image.rgba.data(), {static_cast<unsigned>(image.width), static_cast<unsigned>(image.height)},
            {static_cast<unsigned>(image.cells.x * m_tile), static_cast<unsigned>(image.cells.y * m_tile)});
    m_light->refresh(map, cells);
    m_doors = map.doors;
    m_sprites->doors.clear();
    // Only the new doors are painted: the atlas would otherwise keep growing.
    for (const Door& door : m_doors) {
        const auto [it, added] = m_sprites->doorLooks.try_emplace(Sprites::lookOf(door));
        if (added)
            it->second = m_sprites->atlas.add(paintSprite(door, m_tile));
        m_sprites->doors.push_back(it->second);
    }
    m_changed = m_groundChanged = true;
}

// Flat things first, then everything from back to front.
void Scene::build()
{
    std::vector<const Prop*> order;
    for (const auto& [id, prop] : m_props)
        order.push_back(&prop);
    const auto depth = [](const Prop* p) { return isFlat(p->kind) ? -1.f : p->y; };
    std::stable_sort(order.begin(), order.end(), [&](const Prop* a, const Prop* b) { return depth(a) < depth(b); });

    m_batches.clear();
    m_glows.clear();
    const auto put = [](std::vector<Batch>& batches, const Atlas::Place& place, sf::Vector2f origin) {
        if (place.page < 0)
            return;
        if (batches.empty() || batches.back().page != place.page)
            batches.push_back({place.page, sf::VertexArray(sf::PrimitiveType::Triangles)});
        // Whole pixels, so that the sprites stay crisp.
        appendQuad(batches.back().quads, {std::round(origin.x) + static_cast<float>(place.offset.x), std::round(origin.y) + static_cast<float>(place.offset.y)}, place.rect);
    };
    for (std::size_t i = 0; i < m_doors.size(); ++i)
        put(m_batches, m_sprites->doors[i], sf::Vector2f(static_cast<float>(m_doors[i].pos.x), static_cast<float>(m_doors[i].pos.y)) * tile());
    for (const Prop* p : order) {
        const Sprites::Pair& sprites = m_sprites->get(*p, m_tile);
        put(m_batches, sprites.sprite, sf::Vector2f(p->x, p->y) * tile());
        put(m_glows, sprites.glow, sf::Vector2f(p->x, p->y) * tile());
    }
    m_sprites->atlas.finish();
}

void Scene::draw(sf::RenderTarget& target, const sf::View& view)
{
    if (!m_light)
        return;
    if (std::exchange(m_changed, false))
        build();
    if (std::exchange(m_groundChanged, false))
        (void)m_ground.generateMipmap(); // only a matter of quality when zoomed out
    if (const Rect r = m_light->takeChanges(); r.w > 0) {
        std::vector<std::uint8_t> part;
        const auto width = static_cast<std::size_t>(m_light->width());
        for (int y = r.y; y < r.y + r.h; ++y) {
            const std::uint8_t* row = &m_light->pixels()[(static_cast<std::size_t>(y) * width + static_cast<std::size_t>(r.x)) * 4];
            part.insert(part.end(), row, row + r.w * 4);
        }
        m_lightTexture.update(part.data(), {static_cast<unsigned>(r.w), static_cast<unsigned>(r.h)}, {static_cast<unsigned>(r.x), static_cast<unsigned>(r.y)});
    }

    const sf::IntRect viewport = target.getViewport(view);
    if (viewport.size.x <= 0 || viewport.size.y <= 0)
        return;
    const sf::Vector2u pixels(viewport.size);
    if (m_canvas.getSize() != pixels && !m_canvas.resize(pixels))
        throw std::runtime_error("cannot create a texture");

    // Colours first...
    sf::View whole = view;
    whole.setViewport({{0.f, 0.f}, {1.f, 1.f}});
    m_canvas.setView(whole);
    m_canvas.clear(color(Void, 255));
    m_canvas.draw(sf::Sprite(m_ground), sf::RenderStates(sf::BlendNone));
    drawBatches(m_canvas, m_batches, m_sprites->atlas, OverGround);
    m_canvas.display();

    // ...then the lighting, over the area which the view shows.
    target.setView(view);
    const sf::Vector2f from = view.getCenter() - view.getSize() / 2.f, size = view.getSize(), texture(pixels);
    sf::VertexArray quad(sf::PrimitiveType::TriangleStrip);
    for (const sf::Vector2f corner : {sf::Vector2f{0.f, 0.f}, sf::Vector2f{1.f, 0.f}, sf::Vector2f{0.f, 1.f}, sf::Vector2f{1.f, 1.f}})
        quad.append({from + size.componentWiseMul(corner), sf::Color::White, texture.componentWiseMul(corner)});
    m_shader.setUniform("size", sf::Glsl::Vec2(this->size()));
    sf::RenderStates states(sf::BlendNone);
    states.texture = &m_canvas.getTexture();
    states.shader = &m_shader;
    target.draw(quad, states);

    drawBatches(target, m_glows, m_sprites->atlas, Glowing);
    m_effects.drawWorld(target, m_lights, this->size(), tile());
}

} // namespace dg
