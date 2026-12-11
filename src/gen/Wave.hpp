#pragma once

#include "dg/core/Rng.hpp"

#include <array>
#include <vector>

namespace dg {

// What lies on one side of a tile: two neighbours must agree on it.
enum class Socket : std::uint8_t { Wall, Narrow, Medium, Wide, Open };
constexpr int SocketCount = 5;

// Cells dug across a side by a passage, 0 for the other sockets.
constexpr int passageWidth(Socket s)
{
    return s == Socket::Wall || s == Socket::Open ? 0 : static_cast<int>(s);
}

struct Tile {
    bool room = false;             // else rock or corridors
    std::array<Socket, 4> sides{}; // in the order of Directions
    int weight = 0;
};

// Wave Function Collapse: fills a grid with tiles whose sides all match, with
// walls all around. Row by row; empty in the unlikely case it gives up.
std::vector<Tile> collapseWave(int columns, int rows, Rng& rng);

} // namespace dg
