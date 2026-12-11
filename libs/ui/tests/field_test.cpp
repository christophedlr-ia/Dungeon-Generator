#include "dg/ui/TextField.hpp"

#include "check.hpp"

using namespace dg;
using Key = sf::Keyboard::Key;

namespace {

void press(TextField& field, Key code, bool control = false)
{
    sf::Event::KeyPressed key;
    key.code = code;
    key.control = control;
    field.handle(key);
}

} // namespace

int main()
{
    TextField f(12);
    press(f, Key::Delete);
    CHECK(!f.focused() && f.text().empty());

    // Accents count as one character.
    f.setText("Épée usée");
    f.focus();
    press(f, Key::End);
    press(f, Key::Backspace);
    press(f, Key::Backspace);
    CHECK(f.text() == "Épée us");
    f.insert(U'é');
    press(f, Key::Home);
    press(f, Key::Delete);
    f.insert(U'œ');
    CHECK(f.text() == "œpée usé");
    press(f, Key::Right);
    f.insert(U'-');
    CHECK(f.text() == "œp-ée usé");

    // Typing replaces what is selected.
    press(f, Key::A, true);
    f.insert(U'a');
    f.insert(U'\n');
    f.insert(U'\x7f');
    CHECK(f.text() == "a");
    f.focus();
    press(f, Key::Delete);
    CHECK(f.text().empty());

    f.setText("12345678901234");
    CHECK(f.text() == "123456789012");
    press(f, Key::End);
    f.insert(U'x');
    CHECK(f.text().size() == 12);

    TextField seed(8, TextField::Accepts::UpperAscii);
    for (const char32_t c : std::u32string(U"bm-é7a"))
        seed.insert(c);
    CHECK(seed.text() == "BM-7A");

    TextField number(2, TextField::Accepts::Digits);
    for (const char32_t c : std::u32string(U"-1a٣25"))
        number.insert(c);
    CHECK(number.text() == "12");
    return failures ? 1 : 0;
}
