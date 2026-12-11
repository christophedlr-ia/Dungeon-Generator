#include "ui/ElementDialog.hpp"

#include "gen/Seed.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace dg {

namespace {
constexpr sf::Vector2f Size{920.f, 690.f};
constexpr float Bottom = Size.y - 72.f;
constexpr sf::FloatRect Preview{{350.f, 92.f}, {540.f, Size.y - 204.f}};
constexpr float Gap = 6.f;
} // namespace

ElementDialog::ElementDialog(const Fonts& fonts, std::string title, int tile, bool mayTouch, std::function<void(Result)> accept)
    : Dialog(fonts, std::move(title), Size), m_tile(tile), m_mayTouch(mayTouch), m_accept(std::move(accept))
{
    const float half = (Inner - 8.f) / 2.f;
    m_buttons.push_back({{{Left, Bottom}, {half, 44.f}}, "Relancer", [this] { drawAgain(); }, {}});
    m_buttons.push_back({{{Left + half + 8.f, Bottom}, {half, 44.f}}, "Annuler", [this] { close(); }, {}});
    m_buttons.push_back({{{Preview.position.x, Bottom}, {Preview.size.x, 44.f}}, "Placer sur la carte", [this] { this->accept(); }, {}, true, {}, {}, [this] { return ready(); }});
}

// --- Settings --------------------------------------------------------------------

float ElementDialog::addChoice(float y, const char* heading, int columns, float height, int count, const std::function<std::string(int)>& name,
    std::function<int()> current, std::function<void(int)> choose)
{
    addHeading(heading, {Left, y}, Left + Inner);
    const float width = (Inner - Gap * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    for (int i = 0; i < count; ++i) {
        const sf::Vector2f position{Left + static_cast<float>(i % columns) * (width + Gap), y + Row + static_cast<float>(i / columns) * (height + 3.f)};
        m_buttons.push_back({{position, {width, height}}, name(i),
            [this, choose, i] {
                choose(i);
                request();
            },
            [current, i] { return current() == i; }});
    }
    return y + Row + static_cast<float>((count + columns - 1) / columns) * (height + 3.f) + 9.f;
}

float ElementDialog::addNumbers(float y, const Number& a, const Number& b)
{
    const float half = (Inner - 12.f) / 2.f;
    addHeading(a.heading, {Left, y}, Left + half);
    addHeading(b.heading, {Left + half + 12.f, y}, Left + Inner);
    addNumber({Left, y + Row}, a);
    addNumber({Left + half + 12.f, y + Row}, b);
    return y + Row + 46.f;
}

void ElementDialog::addNumber(sf::Vector2f position, const Number& number)
{
    const std::size_t i = m_numbers.size();
    m_numbers.push_back({m_fields.size(), number});
    m_fields.push_back({{position + sf::Vector2f{40.f, 0.f}, {60.f, 34.f}}, TextField(2, TextField::Accepts::Digits),
        [this] {
            if (readNumbers())
                request();
        },
        [value = number.value] { return std::to_string(*value); }});
    m_fields.back().input.setText(std::to_string(*number.value));
    const auto button = [&](float x, const char* text, int more) {
        m_buttons.push_back({{position + sf::Vector2f{x, 0.f}, {34.f, 34.f}}, text, [this, i, more] {
                                 readNumbers();
                                 setNumber(i, *m_numbers[i].number.value + more);
                                 request();
                             }, {}});
    };
    button(0.f, "-", -1);
    button(106.f, "+", 1);
}

void ElementDialog::setNumber(std::size_t i, int value)
{
    const auto& [field, number] = m_numbers[i];
    *number.value = std::clamp(value, number.least, number.most);
    m_fields[field].input.setText(std::to_string(*number.value));
    m_fields[field].input.blur();
}

bool ElementDialog::readNumbers()
{
    bool changed = false;
    for (std::size_t i = 0; i < m_numbers.size(); ++i) {
        const std::string text = m_fields[m_numbers[i].field].input.text();
        const int before = *m_numbers[i].number.value;
        setNumber(i, text.empty() ? before : std::atoi(text.c_str()));
        changed = changed || *m_numbers[i].number.value != before;
    }
    return changed;
}

float ElementDialog::addOrientation(float y, int& turns, bool& mirrored)
{
    addHeading("Orientation", {Left, y}, Left + Inner);
    static const char* const names[] = {"0°", "90°", "180°", "270°"};
    for (int i = 0; i < 4; ++i)
        m_buttons.push_back({{{Left + static_cast<float>(i) * 50.f, y + Row}, {46.f, 32.f}}, names[i],
            [this, &turns, i] {
                turns = i;
                request();
            },
            [&turns, i] { return turns == i; }});
    m_buttons.push_back({{{Left + 202.f, y + Row}, {Inner - 202.f, 32.f}}, "Miroir",
        [this, &mirrored] {
            mirrored = !mirrored;
            request();
        },
        [&mirrored] { return mirrored; }});
    return y + Row + 44.f;
}

// --- Making it -------------------------------------------------------------------

void ElementDialog::openAgain()
{
    m_result.reset();
    m_dragging = false;
    for (Field& field : m_fields)
        field.input.blur();
    Dialog::open();
    drawAgain();
}

void ElementDialog::drawAgain()
{
    m_text = Seed::randomText();
    readNumbers();
    request();
}

void ElementDialog::accept()
{
    if (!ready())
        return;
    if (readNumbers()) { // what would be set is not what has just been typed
        request();
        return;
    }
    close();
    m_accept(std::move(*m_result));
    m_result.reset();
}

void ElementDialog::update(float dt)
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
        m_job = std::async(std::launch::async, [make = maker(m_text), tile = m_tile, mayTouch = m_mayTouch] {
            Dungeon element = make();
            Draft draft = prepare(element, element.props, element.lights, tile);
            return Result{std::move(element), std::move(draft), mayTouch};
        });
    }
}

sf::FloatRect ElementDialog::previewArea() const
{
    return {area().position + Preview.position, Preview.size};
}

bool ElementDialog::handle(const sf::Event& event)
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

void ElementDialog::drawContent(sf::RenderTarget& target)
{
    for (const Heading& heading : m_headings)
        drawHeading(target, m_fonts, heading.text, heading.position, heading.right);
    drawText(target, m_fonts.regular, utf8(hint()), 15, {Left, m_hintY}, theme::Muted);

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
        drawText(target, m_fonts.bold, utf8(facts(m_result->element)), 17, {middle.x, Preview.position.y + Preview.size.y + 8.f}, theme::Text, Align::Center);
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

std::string counted(std::size_t count, const std::string& name)
{
    return std::to_string(count) + ' ' + name + (count > 1 ? "s" : "");
}

} // namespace dg
