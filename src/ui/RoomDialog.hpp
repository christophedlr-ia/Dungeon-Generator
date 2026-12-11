#pragma once

#include "gen/Element.hpp"
#include "ui/ElementDialog.hpp"

namespace dg {

// A single room.
class RoomDialog : public ElementDialog {
public:
    RoomDialog(const Fonts& fonts, std::function<void(Result)> accept);

    // Whether the map already has an entrance and a throne room.
    void open(bool entrance, bool throne);

private:
    RoomRequest m_request;
    bool m_entrance = false, m_throne = false;

    std::function<Dungeon()> maker(const std::string& text) override;
    std::string facts(const Dungeon& room) const override;
    std::string hint() const override;
};

} // namespace dg
