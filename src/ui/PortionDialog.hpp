#pragma once

#include "dg/ui/Camera.hpp"
#include "dg/ui/Dialog.hpp"
#include "dg/scene/Scene.hpp"
#include "gen/Portion.hpp"

#include <functional>
#include <future>
#include <optional>
#include <string>

namespace dg {

// Where a portion of dungeon gets chosen before it is set on the map.
class PortionDialog : public Dialog {
public:
    // A portion and its picture.
    struct Result {
        Dungeon portion;
        Draft draft;
    };

    PortionDialog(const Fonts& fonts, std::function<void(Result)> accept);

    // Whether the portion may have an entrance and a throne room.
    void open(bool entrance, bool throne);
    bool handle(const sf::Event& event) override;
    void update(float dt);

private:
    std::function<void(Result)> m_accept;
    PortionRequest m_request;
    std::future<Result> m_job;
    bool m_pending = false;   // m_request is not being worked on yet
    std::optional<Result> m_result;
    Scene m_scene;
    Camera m_camera;
    bool m_dragging = false;
    sf::Vector2f m_mouse;

    bool ready() const { return m_result && !m_pending && !m_job.valid(); }
    bool countable() const { return choosesRooms(m_request.algorithm); }
    sf::FloatRect previewArea() const;
    void request();
    void drawAgain();
    void addRooms(int more);
    void accept();
    void drawContent(sf::RenderTarget& target) override;
};

} // namespace dg
