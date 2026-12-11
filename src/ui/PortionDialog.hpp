#pragma once

#include "gen/Portion.hpp"
#include "ui/ElementDialog.hpp"

namespace dg {

// A portion of dungeon, out of an algorithm.
class PortionDialog : public ElementDialog {
public:
    PortionDialog(const Fonts& fonts, std::function<void(Result)> accept);

    // Whether the portion may have an entrance and a throne room.
    void open(bool entrance, bool throne);

private:
    PortionRequest m_request;

    bool countable() const { return choosesRooms(m_request.algorithm); }
    int wanted() const; // 0: up to the algorithm
    void addRooms(int more);
    std::function<Dungeon()> maker(const std::string& text) override;
    std::string facts(const Dungeon& portion) const override;
    std::string hint() const override { return countable() ? "Nombre souhaité, approché au mieux" : "Le relief décide de leur nombre"; }
};

} // namespace dg
