#include "ui/Panel.hpp"

#include "dg/render/Noise.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>

namespace dg {

namespace {
constexpr float Left = 26.f, Inner = Panel::Width - 2.f * Left;
constexpr float SeedY = 140.f, AlgorithmY = 318.f, SizeY = 554.f, FactsY = 624.f;
} // namespace

Panel::Panel(const Fonts& fonts, Actions actions)
    : m_fonts(fonts)
    , m_actions(std::move(actions))
    , m_seed(Seed::MaxCodeLength)
    , m_seedRect({Left, SeedY + 24.f}, {Inner, 38.f})
{
    // Old stone, darker towards the edges.
    constexpr unsigned w = 172, h = 256;
    sf::Image image({w, h});
    for (unsigned y = 0; y < h; ++y)
        for (unsigned x = 0; x < w; ++x) {
            const float u = static_cast<float>(x), v = static_cast<float>(y);
            const float n = fbm(u * 0.03f, v * 0.03f, 9u, 5), edge = std::min({u, static_cast<float>(w) - u, 60.f}) / 60.f;
            const float k = (0.55f + 0.65f * n) * (0.6f + 0.4f * edge) + (cellValue(static_cast<int>(x), static_cast<int>(y), 4u) - 0.5f) * 0.06f;
            image.setPixel({x, y}, sf::Color(static_cast<std::uint8_t>(34.f * k), static_cast<std::uint8_t>(29.f * k), static_cast<std::uint8_t>(34.f * k)));
        }
    if (!m_stone.loadFromImage(image))
        throw std::runtime_error("cannot create the panel texture");
    m_stone.setSmooth(true);

    const float half = (Inner - 8.f) / 2.f, third = (Inner - 12.f) / 3.f;
    m_buttons.push_back({{{Left, SeedY + 70.f}, {half, 36.f}}, "Invoquer la graine", [this] { submit(); }, {}});
    m_buttons.push_back({{{Left + half + 8.f, SeedY + 70.f}, {half, 36.f}}, "Copier la graine", [this] {
                             sf::Clipboard::setString(m_current.code());
                             m_copiedAt = m_time;
                         }, {}});
    m_buttons.push_back({{{Left, SeedY + 116.f}, {Inner, 50.f}}, "Nouveau donjon", [this] { m_actions.newDungeon(); }, {}, true});
    for (int i = 0; i < AlgorithmCount; ++i) {
        const auto algorithm = static_cast<Algorithm>(i);
        const sf::Vector2f position{Left + static_cast<float>(i % 2) * (half + 8.f), AlgorithmY + 24.f + static_cast<float>(i / 2) * 26.f};
        const bool alone = i % 2 == 0 && i + 1 == AlgorithmCount; // takes the whole row
        m_buttons.push_back({{position, {alone ? Inner : half, 24.f}}, label(algorithm), [this, algorithm] { m_actions.setAlgorithm(algorithm); },
            [this, algorithm] { return m_current.algorithm == algorithm; }});
    }
    for (int i = 0; i < 3; ++i) {
        const float x = Left + static_cast<float>(i) * (third + 6.f);
        const auto size = static_cast<DungeonSize>(i);
        m_buttons.push_back({{{x, SizeY + 24.f}, {third, 34.f}}, label(size), [this, size] { m_actions.setSize(size); },
            [this, size] { return m_current.size == size; }});
    }
    const auto inRow = [&](int i) { return sf::FloatRect({Left + static_cast<float>(i) * (third + 6.f), FactsY + 144.f}, {third, 34.f}); };
    m_buttons.push_back({inRow(0), "Noms", [this] { m_actions.toggleNames(); }, [this] { return m_namesShown; }});
    m_buttons.push_back({inRow(1), "Recentrer", [this] { m_actions.recenter(); }, {}});
    m_buttons.push_back({inRow(2), "Exporter", [this] { m_actions.exportMap(); }, {}});
}

void Panel::show(const Dungeon& d)
{
    m_name = d.name;
    m_current = d.seed;
    m_seed.setText(d.seed.code());
    m_seed.blur();

    std::set<Shape> shapes;
    int widths[4] = {}, treasures = 0;
    for (const Room& r : d.rooms) {
        shapes.insert(r.shape);
        treasures += r.role == Role::Treasure;
    }
    for (const Corridor& c : d.corridors)
        ++widths[std::clamp(c.width, 1, 3)];
    const auto n = [](auto v) { return std::to_string(v); };
    m_facts = {
        {"Salles", n(d.rooms.size()) + " (" + n(shapes.size()) + (shapes.size() > 1 ? " formes)" : " forme)")},
        {"Couloirs", n(d.corridors.size())},
        {"Étroits · moyens · larges", n(widths[1]) + " · " + n(widths[2]) + " · " + n(widths[3])},
        {"Portes", n(d.doors.size())},
        {"Trésors", n(treasures)},
    };
}

void Panel::submit()
{
    m_actions.useSeed(m_seed.text());
}

bool Panel::handle(const sf::Event& event)
{
    if (const auto* e = event.getIf<sf::Event::MouseMoved>()) {
        m_mouse = sf::Vector2f(e->position);
        return false;
    }
    if (const auto* e = event.getIf<sf::Event::MouseButtonPressed>()) {
        m_mouse = sf::Vector2f(e->position);
        if (m_mouse.x >= Width) {
            m_seed.blur();
            return false;
        }
        if (e->button != sf::Mouse::Button::Left)
            return true;
        if (m_seedRect.contains(m_mouse)) {
            if (!m_seed.focused())
                m_seed.focus();
            return true;
        }
        for (const Button& b : m_buttons)
            if (b.rect.contains(m_mouse)) {
                b.action();
                return true;
            }
        m_seed.blur();
        return true;
    }
    if (const auto* e = event.getIf<sf::Event::MouseWheelScrolled>())
        return static_cast<float>(e->position.x) < Width;
    if (const auto* e = event.getIf<sf::Event::KeyPressed>(); e && m_seed.focused()) {
        if (e->code == sf::Keyboard::Key::Enter) {
            submit();
            return true;
        }
        if (e->code == sf::Keyboard::Key::Escape) {
            m_seed.setText(m_current.code());
            m_seed.blur();
            return true;
        }
    }
    return m_seed.handle(event);
}

void Panel::drawButton(sf::RenderTarget& target, const Button& b) const
{
    const bool hover = b.rect.contains(m_mouse), active = b.active && b.active();
    const sf::Vector2f p = b.rect.position, s = b.rect.size;
    sf::Color top(46, 38, 40), bottom(24, 19, 22);
    if (b.primary)
        top = sf::Color(128, 26, 28), bottom = sf::Color(62, 10, 14);
    else if (active)
        top = sf::Color(96, 66, 32), bottom = sf::Color(52, 34, 18);
    if (hover) {
        top += sf::Color(26, 20, 16, 0);
        bottom += sf::Color(16, 12, 10, 0);
    }
    const sf::Vertex fill[] = {{p, top}, {{p.x + s.x, p.y}, top}, {{p.x, p.y + s.y}, bottom}, {p + s, bottom}};
    target.draw(fill, 4, sf::PrimitiveType::TriangleStrip);
    drawFrame(target, b.rect, hover || active ? theme::Gold : theme::Bronze);

    std::string text = b.text;
    if (text == "Copier la graine" && m_time - m_copiedAt < 1.6f)
        text = "Copiée !";
    const sf::Font& font = b.primary ? m_fonts.title : m_fonts.bold;
    const unsigned size = b.primary ? 28u : 16u;
    drawText(target, font, utf8(text), size, {p.x + s.x / 2.f, p.y + (s.y - static_cast<float>(size) * 1.32f) / 2.f},
        active || b.primary || hover ? sf::Color(244, 220, 170) : theme::Text, Align::Center);
}

void Panel::draw(sf::RenderTarget& target, float height) const
{
    sf::RectangleShape back({Width, height});
    back.setTexture(&m_stone);
    target.draw(back);
    drawFrame(target, {{7.f, 7.f}, {Width - 14.f, height - 14.f}}, theme::Bronze);

    const float cx = Width / 2.f;
    drawText(target, m_fonts.title, utf8("Générateur de donjons"), 34, {cx, 22.f}, theme::Gold, Align::Center);
    drawOrnament(target, cx, 78.f, Inner / 2.f, theme::Bronze);
    drawText(target, m_fonts.bold, utf8(m_name), 22, {cx, 92.f}, sf::Color(196, 72, 62), Align::Center);

    const auto heading = [&](const char* text, float y) {
        drawText(target, m_fonts.bold, utf8(text), 16, {Left, y}, theme::Gold);
        sf::RectangleShape rule({Inner - 100.f, 1.f});
        rule.setPosition({Left + 100.f, y + 12.f});
        rule.setFillColor(sf::Color(112, 84, 48, 110));
        target.draw(rule);
    };
    heading("Graine", SeedY);
    m_seed.draw(target, m_fonts.bold, m_seedRect, m_time);
    heading("Algorithme", AlgorithmY);
    static const char* const about[] = {"Salles découpées, couloirs ordonnés", "Salles éparses reliées au plus court", "Grottes naturelles et galeries", "Salles polygonales, mur contre mur", "Salles et couloirs creusés en titubant", "Dédale de couloirs et de culs-de-sac", "Reliefs érodés, grottes et lacs", "Tuiles assorties, côté contre côté", "Branches qui poussent comme une plante", "Galeries ramifiées comme du corail", "Quartiers à thème, menant au trône", "Galeries sinueuses de grotte en grotte", "Longs couloirs tortueux, demi-tours rares", "Vallées en grottes, plateaux bâtis"};
    drawText(target, m_fonts.regular, utf8(about[static_cast<int>(m_current.algorithm)]), 15, {Left, AlgorithmY + 207.f}, theme::Muted);
    heading("Taille", SizeY);
    heading("Registre", FactsY);
    float y = FactsY + 26.f;
    for (const auto& [name, value] : m_facts) {
        drawText(target, m_fonts.regular, utf8(name), 17, {Left, y}, theme::Muted);
        sf::Text text(m_fonts.bold, utf8(value), 17);
        drawText(target, m_fonts.bold, utf8(value), 17, {Width - Left - text.getLocalBounds().size.x - 2.f, y}, theme::Text);
        y += 22.f;
    }
    for (const Button& b : m_buttons)
        drawButton(target, b);

    if (height > 890.f) {
        drawOrnament(target, cx, height - 78.f, Inner / 2.f, theme::Bronze);
        drawText(target, m_fonts.regular, utf8("Molette : zoom · Glisser : déplacer"), 15, {cx, height - 66.f}, theme::Muted, Align::Center);
        drawText(target, m_fonts.regular, utf8("N : nouveau · E : exporter · F11 : plein écran"), 15, {cx, height - 44.f}, theme::Muted, Align::Center);
    }
}

} // namespace dg
