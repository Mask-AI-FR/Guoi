#include "look/themes.hpp"
#include "look/tokens.hpp"
#include "terminal/colours.hpp"
#include "terminal/row_letters.hpp"
#include "terminal/screen.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>

using namespace guoi;
using namespace guoi::terminal;

namespace {

Colour numbered(int number) { return {Colour::Kind::numbered, static_cast<std::uint8_t>(number), 0, 0}; }

bool same(bamboo::Color a, bamboo::Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

// The colours of the app are the same for all tests; this gives them back.
struct Colours {
    std::string before = std::string(look::theme_id());
    explicit Colours(std::string_view id) { look::choose(id); }
    explicit Colours(look::Shade now) { look::choose(now == look::Shade::dark ? look::kDefaultDark : look::kDefaultLight); }
    ~Colours() { look::choose(before); }
};

// The worst of everything a program can ask for by number.
float hardest_to_read(bool swapped) {
    float out = 21;
    for (int letters = -1; letters < 256; ++letters) {
        for (int behind = -1; behind < 256; ++behind) {
            Style style;
            if (letters >= 0) style.letters = numbered(letters);
            if (behind >= 0) style.behind = numbered(behind);
            style.swapped = swapped;
            const Paint paint = paint_of(style);
            out = std::min(out, look::contrast(paint.letters, paint.behind.value_or(look::tokens().slab)));
        }
    }
    return out;
}

} // namespace

TEST_CASE("whatever colours a program chooses, its words can be read") {
    for (const look::Theme& theme : look::themes()) {
        CAPTURE(theme.name);
        const Colours now(theme.id);
        CHECK(hardest_to_read(false) >= 4.4f); // 4.5, less what is lost in whole numbers
        CHECK(hardest_to_read(true) >= 4.4f);
    }
}

TEST_CASE("weak words are weaker than others, and can still be read") {
    for (const look::Theme& theme : look::themes()) {
        CAPTURE(theme.name);
        const Colours now(theme.id);
        Style style;
        const float usual = look::contrast(paint_of(style).letters, look::tokens().slab);
        style.weak = true;
        const float weak = look::contrast(paint_of(style).letters, look::tokens().slab);
        CHECK(weak < usual - 0.5f);
        CHECK(weak >= 4.4f);
    }
}

TEST_CASE("pictures made of blocks keep their exact colour") {
    const Colours now(look::Shade::dark);
    Style style;
    style.letters = {Colour::Kind::exact, 30, 20, 20};
    const Paint paint = paint_of(style);
    CHECK(paint.exact.r == 30);
    CHECK(paint.letters.r > 30);
}

TEST_CASE("the arrow at the end of a coloured plate has the colour of that plate") {
    for (const look::Shade shade : {look::Shade::dark, look::Shade::light}) {
        const Colours now(shade);
        for (int number = 0; number < 256; ++number) {
            Style plate, arrow, end;
            plate.behind = arrow.letters = end.letters = numbered(number);
            arrow.behind = numbered(3); // another plate comes after it
            CHECK(same(paint_of(arrow).plate, *paint_of(plate).behind));
            CHECK(same(paint_of(end).plate, *paint_of(plate).behind));
        }
    }
}

TEST_CASE("swapped colours are a plate with dark words on it") {
    const Colours now(look::Shade::dark);
    Style style;
    style.swapped = true;
    const Paint paint = paint_of(style);
    REQUIRE(paint.behind);
    CHECK(paint.behind->r == look::tokens().text.r);
    CHECK(paint.letters.r == look::tokens().slab.r);
}

TEST_CASE("programs that ask learn whether the screen is dark") {
    for (const look::Shade shade : {look::Shade::dark, look::Shade::light}) {
        const Colours now(shade);
        const Colour behind = colours_to_tell()(Screen::kBehind);
        CHECK((behind.red < 128) == (shade == look::Shade::dark));
    }
}

TEST_CASE("a row is one piece of text until a sign breaks the columns") {
    Line row;
    const auto pieces = [&row](std::u32string_view signs) {
        RowLetters letters;
        int cell = 0;
        for (const char32_t sign : signs) {
            const int cells = sign == U'面' ? 2 : 1;
            letters.add(sign, cell, cells, {});
            cell += cells;
        }
        return letters.take(row);
    };
    REQUIRE(pieces(U"one two").size() == 1);
    CHECK(pieces(U"one two")[0].text == "one two");
    CHECK(pieces(U"   one").at(0).cell == 3); // nothing to draw before it
    CHECK(pieces(U"    ").empty());
    const auto bread = pieces(U"a面b");
    REQUIRE(bread.size() == 1);
    CHECK(bread[0].text == "a面b");
}

TEST_CASE("nothing a program writes turns the rest of its row around") {
    Screen screen({40, 2});
    // With an Arabic letter in the row, the drawing of text obeys such signs. The
    // first and the last take no cell of their own, the two in the middle do.
    screen.feed("e\u0301 pay\u202E \u2066all\u2069 \u0628\uFEFF");
    const Line row = screen.row(0);
    RowLetters letters;
    for (int cell = 0; cell < static_cast<int>(row.cells.size()); ++cell) letters.add(row.cells[static_cast<std::size_t>(cell)], cell, 1, {});
    std::string seen;
    for (const RowLetters::Piece& piece : letters.take(row)) seen += piece.text;
    CHECK(seen == "e\u0301 pay \uFFFDall\uFFFD \u0628");
}

TEST_CASE("words that look different are parts of one piece") {
    Line row;
    RowLetters letters;
    Style line_through;
    line_through.crossed_out = true;
    letters.add(U'a', 0, 1, {{10, 10, 10}, {}});
    letters.add(U'b', 1, 1, {{200, 10, 10}, {}});
    letters.add(U'c', 2, 1, {{200, 10, 10}, line_through});
    const auto pieces = letters.take(row);
    REQUIRE(pieces.size() == 1);
    REQUIRE(pieces[0].runs.size() == 3);
    CHECK(pieces[0].runs[1].text == "b");
    CHECK(pieces[0].runs[2].strikethrough);
}
