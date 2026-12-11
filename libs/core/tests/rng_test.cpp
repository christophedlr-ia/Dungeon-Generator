// The values below are frozen. Should one of these tests fail, the code is to
// be fixed, never the values: every dungeon of every seed relies on them.
#include "dg/core/Rng.hpp"

#include "check.hpp"

using namespace dg;

int main()
{
    // Hashes.
    CHECK(hashText("") == 0xCBF29CE484222325u);
    CHECK(hashText("a") == 0xAF63DC4C8601EC8Cu);
    CHECK(hashText("BM-ABC") == 0xF3ED7F2AD22BF821u);
    CHECK(hashText("\xC3\xA9") == 0x0AC21707B7181E01u); // signed or not, a char gives the same hash
    CHECK(hashCell(0, 0) == 0u);
    CHECK(hashCell(1, 2) == 0x7FE859FBu);
    CHECK(hashCell(2, 1) == 0xF620F42Cu);
    CHECK(hashCell(-3, 7, 99) == 0x8A0385F9u);

    // Reference values of SplitMix64.
    Rng reference(0);
    CHECK(reference.next() == 0xE220A8397B1DCDAFu);
    CHECK(reference.next() == 0x6E789E6AA1B965F4u);
    CHECK(reference.next() == 0x06C45D188009454Fu);
    CHECK(Rng(42, "layout").next() == 0xFC55DFFFD9893026u);

    // Draws.
    Rng ranges(42);
    for (const int expected : {0, -4, 2, -3, 1, 4, 2, 1})
        CHECK(ranges.range(-5, 5) == expected);
    Rng units(42);
    for (const float expected : {0x1.7bae64p-1f, 0x1.477f18p-3f, 0x1.1d499cp-2f, 0x1.607384p-2f})
        CHECK(units.unit() == expected);
    Rng reals(42);
    for (const float expected : {0x1.eeb99p-1f, -0x1.5c4074p+0f, -0x1.c56cc8p-1f, -0x1.3f18f8p-1f})
        CHECK(reals.real(-2.f, 2.f) == expected);
    Rng picks(42);
    for (const int expected : {10, 30, 10, 30, 10, 30})
        CHECK(picks.pick(std::vector<int>{10, 20, 30}) == expected);
    std::vector<int> items{0, 1, 2, 3, 4, 5, 6, 7};
    Rng(42).shuffle(items);
    CHECK((items == std::vector<int>{5, 4, 2, 1, 0, 6, 7, 3}));

    // An empty range draws nothing, which keeps the stream in step.
    Rng idle(7), twin(7);
    CHECK(idle.range(3, 3) == 3 && idle.range(3, 1) == 3);
    CHECK(idle.next() == twin.next());

    // Bounds.
    Rng any(1);
    bool low = false, high = false;
    for (int i = 0; i < 10000; ++i) {
        const int n = any.range(1, 6);
        CHECK(n >= 1 && n <= 6);
        low = low || n == 1, high = high || n == 6;
        const float u = any.unit();
        CHECK(u >= 0.f && u < 1.f);
        CHECK(!any.chance(0) && any.chance(100));
    }
    CHECK(low && high);

    return failures ? 1 : 0;
}
