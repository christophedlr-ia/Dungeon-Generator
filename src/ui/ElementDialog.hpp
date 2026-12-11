#pragma once

#include "dg/scene/Scene.hpp"
#include "dg/ui/Camera.hpp"
#include "dg/ui/Dialog.hpp"
#include "gen/Dungeon.hpp"

#include <functional>
#include <future>
#include <optional>
#include <string>
#include <vector>

namespace dg {

// Where something gets made to measure before it is set on the map: settings on
// the left, the result on the right.
class ElementDialog : public Dialog {
public:
    // What to set on the map, and its picture.
    struct Result {
        Dungeon element;
        Draft draft;
        bool mayTouch = false; // see fits()
    };

    bool handle(const sf::Event& event) override;
    void update(float dt);

protected:
    static constexpr float Left = 30.f, Inner = 292.f, Top = 88.f;
    static constexpr float Row = 26.f; // from the heading of a group to its first row

    // `tile`: pixels per cell of the picture.
    ElementDialog(const Fonts& fonts, std::string title, int tile, bool mayTouch, std::function<void(Result)> accept);

    void openAgain();
    // Makes it again, with the current settings.
    void request() { m_pending = true; }
    // Null until there is one.
    const Dungeon* shown() const { return m_result ? &m_result->element : nullptr; }

    // --- Groups of settings, for the constructors -----------------------------
    // Buttons in rows; returns where the next group goes.
    float addChoice(float y, const char* heading, int columns, float height, int count, const std::function<std::string(int)>& name,
        std::function<int()> current, std::function<void(int)> choose);
    template <typename E>
    float addChoice(float y, const char* heading, int columns, float height, int count, E& value)
    {
        return addChoice(y, heading, columns, height, count, [](int i) { return std::string(label(static_cast<E>(i))); },
            [&value] { return static_cast<int>(value); }, [&value](int i) { value = static_cast<E>(i); });
    }
    // Two numbers side by side.
    struct Number {
        const char* heading;
        int* value;
        int least, most;
    };
    float addNumbers(float y, const Number& a, const Number& b);
    float addOrientation(float y, int& turns, bool& mirrored);
    void addHeading(const char* text, sf::Vector2f position, float right) { m_headings.push_back({text, position, right}); }

    // --- For the dialogs to fill in -------------------------------------------
    // How to make it, aside: must not refer to the dialog. `text` is a seed.
    virtual std::function<Dungeon()> maker(const std::string& text) = 0;
    virtual std::string facts(const Dungeon& element) const = 0;
    // Line of advice, at m_hintY.
    virtual std::string hint() const { return {}; }
    float m_hintY = 0.f;

private:
    struct Heading {
        std::string text;
        sf::Vector2f position;
        float right;
    };
    struct Entry {
        std::size_t field;
        Number number;
    };

    int m_tile;
    bool m_mayTouch;
    std::function<void(Result)> m_accept;
    std::vector<Heading> m_headings;
    std::vector<Entry> m_numbers;
    std::string m_text;
    std::future<Result> m_job;
    bool m_pending = false; // the settings are not being worked on yet
    std::optional<Result> m_result;
    Scene m_scene;
    Camera m_camera;
    bool m_dragging = false;
    sf::Vector2f m_mouse;

    bool ready() const { return m_result && !m_pending && !m_job.valid(); }
    sf::FloatRect previewArea() const;
    void drawAgain();
    void accept();
    void addNumber(sf::Vector2f position, const Number& number);
    void setNumber(std::size_t i, int value);
    // Takes what was typed into account; true when something has changed.
    bool readNumbers();
    void drawContent(sf::RenderTarget& target) override;
};

// "1 salle", "2 salles"...
std::string counted(std::size_t count, const std::string& name);

} // namespace dg
