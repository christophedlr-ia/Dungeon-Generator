#pragma once

#include "dg/core/Geometry.hpp"

#include <cstddef>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace dg {

// Rectangle of values, stored row by row.
template <typename T>
class Grid {
    static_assert(!std::is_same_v<T, bool>, "std::vector<bool> has no references: use std::uint8_t");

public:
    Grid() = default;
    Grid(int width, int height, const T& value = T{})
        : m_width(checked(width)), m_height(checked(height)), m_values(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), value) {}

    int width() const { return m_width; }
    int height() const { return m_height; }
    std::size_t size() const { return m_values.size(); }

    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < m_width && y < m_height; }
    // Both expect a cell of the grid.
    std::size_t index(int x, int y) const { return static_cast<std::size_t>(y) * static_cast<std::size_t>(m_width) + static_cast<std::size_t>(x); }
    Point point(std::size_t index) const
    {
        const auto width = static_cast<std::size_t>(m_width);
        return {static_cast<int>(index % width), static_cast<int>(index / width)};
    }

    // Unchecked: the cell must lie inside.
    T& operator[](Point p) { return m_values[index(p.x, p.y)]; }
    const T& operator[](Point p) const { return m_values[index(p.x, p.y)]; }
    T& operator[](std::size_t i) { return m_values[i]; }
    const T& operator[](std::size_t i) const { return m_values[i]; }

    // Checked: the cells around the grid read as `outside`, and writing there
    // does nothing.
    T at(int x, int y, const T& outside = T{}) const { return inside(x, y) ? m_values[index(x, y)] : outside; }
    void set(int x, int y, const T& value)
    {
        if (inside(x, y))
            m_values[index(x, y)] = value;
    }
    // Same for a whole box, which may overflow.
    void fill(int x0, int y0, int width, int height, const T& value)
    {
        for (int y = y0; y < y0 + height; ++y)
            for (int x = x0; x < x0 + width; ++x)
                set(x, y, value);
    }

    // Row by row, in the order of the indices.
    auto begin() { return m_values.begin(); }
    auto end() { return m_values.end(); }
    auto begin() const { return m_values.begin(); }
    auto end() const { return m_values.end(); }

    bool operator==(const Grid&) const = default;

private:
    int m_width = 0, m_height = 0;
    std::vector<T> m_values;

    static int checked(int side)
    {
        if (side < 0)
            throw std::invalid_argument("a grid cannot have a negative size");
        return side;
    }
};

} // namespace dg
