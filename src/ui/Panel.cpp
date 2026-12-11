#include "ui/Panel.hpp"

#include <algorithm>
#include <set>

namespace dg {

namespace {
constexpr float SeedY = 140.f, AlgorithmY = 318.f, SizeY = 554.f, FactsY = 624.f;
constexpr std::size_t CopyButton = 1, FirstAlgorithm = 4;
} // namespace

Panel::Panel(const Fonts& fonts, Actions actions)
    : SidePanel(fonts, "Générateur de donjons")
    , m_actions(std::move(actions))
{
    const auto submit = [this] { m_actions.useSeed(m_fields[0].input.text()); };
    m_fields.push_back({{{Left, SeedY + 24.f}, {Inner, 38.f}}, TextField(Seed::MaxCodeLength, TextField::Accepts::UpperAscii), submit,
        [this] { return m_current.code(); }});

    const float half = (Inner - 8.f) / 2.f, third = (Inner - 12.f) / 3.f;
    m_buttons.push_back({{{Left, SeedY + 70.f}, {half, 36.f}}, "Invoquer la graine", submit, {}});
    m_buttons.push_back({{{Left + half + 8.f, SeedY + 70.f}, {half, 36.f}}, "Copier la graine", [this] {
                             sf::Clipboard::setString(m_current.code());
                             m_copiedUntil = m_time + 1.6f;
                         }, {}});
    m_buttons.push_back({{{Left, SeedY + 116.f}, {Inner, 50.f}}, "Nouveau donjon", [this] { m_actions.newDungeon(); }, {}, true});
    m_buttons.push_back({{{Left + Inner - 84.f, AlgorithmY - 2.f}, {84.f, 24.f}}, "Hybride", [this] { m_actions.toggleHybrid(); }, [this] { return m_wanted.hybrid(); }});
    for (int i = 0; i < AlgorithmCount; ++i) {
        const auto algorithm = static_cast<Algorithm>(i);
        const sf::Vector2f position{Left + static_cast<float>(i % 2) * (half + 8.f), AlgorithmY + 24.f + static_cast<float>(i / 2) * 26.f};
        const bool alone = i % 2 == 0 && i + 1 == AlgorithmCount; // takes the whole row
        m_buttons.push_back({{position, {alone ? Inner : half, 24.f}}, label(algorithm), [this, algorithm] { m_wanted.hybrid() ? m_actions.cyclePart(algorithm) : m_actions.setAlgorithm(algorithm); },
            [this, algorithm] { return m_wanted.hybrid() ? m_wanted.find(algorithm) != nullptr : m_wanted.algorithm == algorithm; }, false, {},
            [this, algorithm] { m_actions.removePart(algorithm); }});
    }
    for (int i = 0; i < 3; ++i) {
        const float x = Left + static_cast<float>(i) * (third + 6.f);
        const auto size = static_cast<DungeonSize>(i);
        m_buttons.push_back({{{x, SizeY + 24.f}, {third, 34.f}}, label(size), [this, size] { m_actions.setSize(size); },
            [this, size] { return m_wanted.size == size; }});
    }
    const auto inRow = [&](int i) { return sf::FloatRect({Left + static_cast<float>(i) * (third + 6.f), FactsY + 150.f}, {third, 34.f}); };
    m_buttons.push_back({inRow(0), "Noms", [this] { m_actions.toggleNames(); }, [this] { return m_namesShown; }});
    m_buttons.push_back({inRow(1), "Recentrer", [this] { m_actions.recenter(); }, {}});
    m_buttons.push_back({inRow(2), "Exporter", [this] { m_actions.exportMap(); }, {}});
}

void Panel::update(float dt)
{
    SidePanel::update(dt);
    m_buttons[CopyButton].text = m_time < m_copiedUntil ? "Copiée !" : "Copier la graine";
}

void Panel::setWanted(const Seed& seed)
{
    static const char* const letters[] = {"P", "M", "G"};
    m_wanted = seed;
    for (int i = 0; i < AlgorithmCount; ++i) {
        const Seed::Part* part = seed.find(static_cast<Algorithm>(i));
        m_buttons[FirstAlgorithm + static_cast<std::size_t>(i)].badge = part ? letters[static_cast<int>(part->size)] : "";
    }
}

void Panel::show(const Dungeon& d)
{
    m_name = d.name;
    m_current = d.seed;
    m_fields[0].input.setText(d.seed.code());
    m_fields[0].input.blur();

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
        {"Dimensions", n(d.width()) + " × " + n(d.height()) + " cases"},
        {"Salles", n(d.rooms.size()) + " (" + n(shapes.size()) + (shapes.size() > 1 ? " formes)" : " forme)")},
        {"Couloirs", n(d.corridors.size())},
        {"Étroits · moyens · larges", n(widths[1]) + " · " + n(widths[2]) + " · " + n(widths[3])},
        {"Portes", n(d.doors.size())},
        {"Trésors", n(treasures)},
    };
}

void Panel::drawContent(sf::RenderTarget& target, float height) const
{
    const float cx = Width / 2.f;
    drawText(target, m_fonts.bold, utf8(m_name), 22, {cx, 92.f}, sf::Color(196, 72, 62), Align::Center);

    const auto heading = [&](const char* text, float y) { drawHeading(target, m_fonts, text, {Left, y}, Width - Left); };
    heading("Graine", SeedY);
    drawHeading(target, m_fonts, m_wanted.hybrid() ? "Algorithmes" : "Algorithme", {Left, AlgorithmY}, Width - Left - 92.f);
    static const char* const about[] = {"Salles découpées, couloirs ordonnés", "Salles éparses reliées au plus court", "Grottes naturelles et galeries", "Salles polygonales, mur contre mur", "Salles et couloirs creusés en titubant", "Dédale de couloirs et de culs-de-sac", "Reliefs érodés, grottes et lacs", "Tuiles assorties, côté contre côté", "Branches qui poussent comme une plante", "Galeries ramifiées comme du corail", "Quartiers à thème, menant au trône", "Galeries sinueuses de grotte en grotte", "Longs couloirs tortueux, demi-tours rares", "Vallées en grottes, plateaux bâtis"};
    drawText(target, m_fonts.regular, utf8(m_wanted.hybrid() ? "Clic : petit, moyen, grand · clic droit : retirer" : about[static_cast<int>(m_wanted.algorithm)]), 15, {Left, AlgorithmY + 207.f}, theme::Muted);
    heading(m_wanted.hybrid() ? "Taille globale" : "Taille", SizeY);
    heading("Registre", FactsY);
    float y = FactsY + 24.f;
    for (const auto& [name, value] : m_facts) {
        drawLine(target, y, name, value);
        y += 20.f;
    }
    if (height > 890.f) {
        drawOrnament(target, cx, height - 78.f, Inner / 2.f, theme::Bronze);
        drawText(target, m_fonts.regular, utf8("Molette : zoom · Glisser : déplacer"), 15, {cx, height - 66.f}, theme::Muted, Align::Center);
        drawText(target, m_fonts.regular, utf8("N : nouveau · E : exporter · F11 : plein écran"), 15, {cx, height - 44.f}, theme::Muted, Align::Center);
    }
}

} // namespace dg
