#pragma once

#include "gen/Element.hpp"
#include "ui/ElementDialog.hpp"

namespace dg {

// A corridor, which leads nowhere by itself.
class CorridorDialog : public ElementDialog {
public:
    CorridorDialog(const Fonts& fonts, std::function<void(Result)> accept);

    void open() { openAgain(); }

private:
    CorridorRequest m_request;

    std::function<Dungeon()> maker(const std::string& text) override;
    std::string facts(const Dungeon& corridor) const override;
    std::string hint() const override;
};

} // namespace dg
