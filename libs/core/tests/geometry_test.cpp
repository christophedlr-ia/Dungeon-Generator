#include "dg/core/Geometry.hpp"

#include "check.hpp"

using namespace dg;

int main()
{
    CHECK((Point{} == Point{0, 0}));
    CHECK((Point{1, 2} != Point{2, 1}));
    CHECK((Rect{1, 2, 3, 4} != Rect{1, 2, 4, 3}));

    CHECK(distance2({1, 2}, {1, 2}) == 0);
    CHECK(distance2({1, 2}, {4, 6}) == 25);
    CHECK(distance2({4, 6}, {1, 2}) == 25);
    CHECK(distance2({-1, -1}, {1, 1}) == 8);

    // The order is part of the contract.
    CHECK((Directions[0] == Point{1, 0}));
    CHECK((Directions[1] == Point{0, 1}));
    CHECK((Directions[2] == Point{-1, 0}));
    CHECK((Directions[3] == Point{0, -1}));

    return failures ? 1 : 0;
}
