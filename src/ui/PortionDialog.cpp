#include "ui/PortionDialog.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace dg {

namespace {
constexpr sf::Vector2f Size{920.f, 640.f};
constexpr float Left = 30.f, Inner = 292.f;
constexpr float AlgorithmY = 88.f, SizeY = 324.f, RoomsY = 402.f;
constexpr sf::FloatRect Preview{{350.f, 92.f}, {540.f, 434.f}};
constexpr int Tile = 16;
constexpr int MaxRooms = 99;
} // namespace

PortionDialog::PortionDialog(const Fonts& fonts, std::function<void(Result)> accept)
    : Dialog(fonts, "Nouvelle portion", Size), m_accept(std::move(accept))
{
    const float half = (Inner - 8.f) / 2.f, third = (Inner - 12.f) / 3.f;
    for (int i = 0; i < AlgorithmCount; ++i) {
        const auto algorithm = static_cast<Algorithm>(i);
        m_buttons.push_back({{{Left + static_cast<float>(i % 2) * (half + 8.f), AlgorithmY + 26.f + static_cast<float>(i / 2) * 29.f}, {half, 26.f}}, label(algorithm),
            [this, algorithm] {
                m_request.algorithm = algorithm;
                request();
            },
            [this, algorithm] { return m_request.algorithm == algorithm; }});
    }
    static const char* const sizes[] = {"Petite", "Moyenne", "Grande"};
    for (int i = 0; i < 3; ++i) {
        const auto size = static_cast<DungeonSize>(i);
        m_buttons.push_back({{{Left + static_cast<float>(i) * (third + 6.f), SizeY + 26.f}, {third, 34.f}}, sizes[i],
            [this, size] {
                m_request.size = size;
                request();
            },
            [this, size] { return m_request.size == size; }});
    }

    const auto able = [this] { return countable(); };
    const float row = RoomsY + 26.f;
    m_fields.push_back({{{Left + 44.f, row}, {70.f, 36.f}}, TextField(2, TextField::Accepts::Digits), [this] { request(); },
        [this] { return m_request.rooms > 0 ? std::to_string(m_request.rooms) : std::string(); }, able});
    m_buttons.push_back({{{Left, row}, {38.f, 36.f}}, "-", [this] { addRooms(-1); }, {}, false, {}, {}, able});
    m_buttons.push_back({{{Left + 120.f, row}, {38.f, 36.f}}, "+", [this] { addRooms(1); }, {}, false, {}, {}, able});
    m_buttons.push_back({{{Left + Inner - 122.f, row}, {122.f, 36.f}}, "Automatique",
        [this] {
            m_fields[0].input.setText("");
            request();
        },
        [this] { return m_fields[0].input.text().empty(); }, false, {}, {}, able});

    m_buttons.push_back({{{Left, 524.f}, {Inner, 38.f}}, "Relancer", [this] { drawAgain(); }, {}});
    m_buttons.push_back({{{Left, 574.f}, {Inner, 38.f}}, "Annuler", [this] { close(); }, {}});
    m_buttons.push_back({{{Preview.position.x, 568.f}, {Preview.size.x, 48.f}}, "Placer sur la carte", [this] { this->accept(); }, {}, true, {}, {}, [this] { return ready(); }});
}

void PortionDialog::open(bool entrance, bool throne)
{
    m_request.entrance = entrance;
    m_request.throne = throne;
    m_result.reset();
    m_dragging = false;
    m_fields[0].input.blur();
    Dialog::open();
    drawAgain();
}

void PortionDialog::request()
{
    m_request.rooms = std::atoi(m_fields[0].input.text().c_str());
    if (m_request.rooms == 0)
        m_fields[0].input.setText("");
    m_pending = true;
}

void PortionDialog::drawAgain()
{
    m_request.text = Seed::randomText();
    request();
}

void PortionDialog::addRooms(int more)
{
    const int now = m_fields[0].input.text().empty() && m_result ? static_cast<int>(m_result->portion.rooms.size()) : std::atoi(m_fields[0].input.text().c_str());
    m_fields[0].input.setText(std::to_string(std::clamp(now + more, 1, MaxRooms)));
    m_fields[0].input.blur();
    request();
}

void PortionDialog::accept()
{
    if (!ready())
        return;
    close();
    m_accept(std::move(*m_result));
    m_result.reset();
}

void PortionDialog::update(float dt)
{
    Form::update(dt);
    m_scene.update(dt);
    if (m_job.valid() && m_job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        Result result = m_job.get();
        if (!m_pending && isOpen()) { // otherwise the settings have changed since
            m_scene.show(result.draft);
            m_camera.setMap(m_scene.size());
            m_result = std::move(result);
        }
    }
    if (!isOpen()) {
        m_pending = false;
    } else if (m_pending && !m_job.valid()) {
        m_pending = false;
        m_job = std::async(std::launch::async, [request = m_request] {
            Dungeon portion = generatePortion(request);
            Draft draft = prepare(portion, portion.props, portion.lights, Tile);
            return Result{std::move(portion), std::move(draft)};
        });
    }
}

sf::FloatRect PortionDialog::previewArea() const
{
    return {area().position + Preview.position, Preview.size};
}

bool PortionDialog::handle(const sf::Event& event)
{
    if (!isOpen())
        return false;
    if (const auto* e = event.getIf<sf::Event::MouseMoved>()) {
        const sf::Vector2f mouse(e->position);
        if (m_dragging)
            m_camera.pan(mouse - m_mouse);
        m_mouse = mouse;
    } else if (const auto* wheel = event.getIf<sf::Event::MouseWheelScrolled>()) {
        if (const sf::Vector2f mouse(wheel->position); previewArea().contains(mouse))
            m_camera.zoomAt(mouse, std::pow(1.18f, wheel->delta));
    } else if (const auto* press = event.getIf<sf::Event::MouseButtonPressed>()) {
        m_dragging = previewArea().contains(sf::Vector2f(press->position));
    } else if (event.is<sf::Event::MouseButtonReleased>() || event.is<sf::Event::FocusLost>()) {
        m_dragging = false;
    }
    return Dialog::handle(event);
}

void PortionDialog::drawContent(sf::RenderTarget& target)
{
    drawHeading(target, m_fonts, "Algorithme", {Left, AlgorithmY}, Left + Inner);
    drawHeading(target, m_fonts, "Taille", {Left, SizeY}, Left + Inner);
    drawHeading(target, m_fonts, "Salles", {Left, RoomsY}, Left + Inner);
    drawText(target, m_fonts.regular, utf8(countable() ? "Nombre souhaité, approché au mieux" : "Le relief décide de leur nombre"), 15, {Left, RoomsY + 68.f}, theme::Muted);

    const sf::Vector2f middle = Preview.position + Preview.size / 2.f;
    sf::RectangleShape back(Preview.size);
    back.setPosition(Preview.position);
    back.setFillColor(theme::Background);
    target.draw(back);
    if (m_result) {
        const sf::View view = target.getView();
        m_camera.setArea(previewArea(), sf::Vector2f(target.getSize()));
        m_scene.draw(target, m_camera.view());
        target.setView(view);

        const Dungeon& d = m_result->portion;
        const auto counted = [](std::size_t n, const std::string& name) { return std::to_string(n) + ' ' + name + (n > 1 ? "s" : ""); };
        std::string facts = counted(d.rooms.size(), "salle");
        if (countable() && m_request.rooms > 0 && static_cast<int>(d.rooms.size()) != m_request.rooms)
            facts += " (" + counted(static_cast<std::size_t>(m_request.rooms), "souhaitée") + ")";
        facts += " · " + counted(d.corridors.size(), "couloir") + " · " + counted(d.doors.size(), "porte")
            + " · " + std::to_string(d.width()) + " × " + std::to_string(d.height()) + " cases";
        drawText(target, m_fonts.bold, utf8(facts), 17, {middle.x, 534.f}, theme::Text, Align::Center);
    }
    if (!ready()) {
        sf::RectangleShape veil(Preview.size);
        veil.setPosition(Preview.position);
        veil.setFillColor(sf::Color(5, 4, 8, 150));
        target.draw(veil);
        drawText(target, m_fonts.title, utf8("Les ténèbres s'assemblent…"), 30, middle - sf::Vector2f{0.f, 20.f}, sf::Color(170, 50, 46), Align::Center);
    }
    drawFrame(target, Preview, theme::Bronze);
}

} // namespace dg
