#include "terminal/history.hpp"
#include "terminal/line.hpp"

#include <doctest/doctest.h>

#include <string_view>

using namespace guoi::terminal;

namespace {

Line line(std::u32string_view signs, const Style& style = {}, bool continues = false) {
    Line out;
    for (const char32_t sign : signs) add_cell(out, sign, style);
    out.continues = continues;
    return out;
}

Style red() {
    Style out;
    out.letters = {Colour::Kind::numbered, 1, 0, 0};
    return out;
}

std::string all(const History& history) {
    std::string out;
    for (auto number = history.first(); number < history.end(); ++number) out += text_of(history.row(number)) + "|";
    return out;
}

} // namespace

TEST_CASE("a row gives back its words without the spaces at the end") {
    CHECK(text_of(line(U"cost: 12 €   ")) == "cost: 12 €");
    CHECK(text_of(line(U"cost: 12 €"), 6, 8) == "12");
    CHECK(text_of(Line{}) == "");
    Line gaps = line(U"a");
    add_cell(gaps, 0, {});
    add_cell(gaps, U'b', {});
    CHECK(text_of(gaps) == "a b");
}

TEST_CASE("empty cells at the end of a row take no room, coloured ones stay") {
    Line plain = line(U"ab");
    add_cell(plain, 0, {});
    add_cell(plain, 0, red());
    trim(plain);
    CHECK(plain.cells.size() == 2);
    CHECK(plain.spans.size() == 1);

    Style bar;
    bar.behind = {Colour::Kind::numbered, 4, 0, 0};
    Line coloured = line(U"ab");
    add_cell(coloured, 0, bar);
    trim(coloured);
    CHECK(coloured.cells.size() == 3);
}

TEST_CASE("a long row breaks into rows, and those become the same row again") {
    Line whole = line(U"abc");
    for (const char32_t sign : std::u32string_view(U"defgh")) add_cell(whole, sign, red());
    whole.marks.emplace_back(4, U"\u0301");
    const std::vector<Line> rows = broken(whole, 3);
    REQUIRE(rows.size() == 3);
    CHECK(text_of(rows[1]) == "de\u0301f");
    CHECK_FALSE(rows[0].continues);
    CHECK(rows[1].continues);
    CHECK(rows[2].spans.front().style == red());

    const Line again = joined(rows, 3);
    CHECK(again.cells == whole.cells);
    CHECK(again.marks == whole.marks);
    REQUIRE(again.spans.size() == 2 + 1); // one break stays inside the red part
    CHECK(again.spans.back().end == 8);
}

TEST_CASE("a wide sign is never torn, and leaves no gap when its row gets longer again") {
    Line whole = line(U"ab");
    add_cell(whole, U'漢', {});
    add_cell(whole, kSecondHalf, {});
    add_cell(whole, U'c', {});
    const std::vector<Line> rows = broken(whole, 3);
    REQUIRE(rows.size() == 2);
    CHECK(text_of(rows[0]) == "ab");
    CHECK(text_of(rows[1]) == "漢c");
    CHECK(text_of(joined(rows, 3)) == "ab漢c");
}

TEST_CASE("the spaces before a break count when the parts come together") {
    std::vector<Line> rows{line(U"ab"), line(U"cd", {}, true)}; // four cells wide, two of them empty
    CHECK(text_of(joined(rows, 4)) == "ab  cd");
}

TEST_CASE("the history keeps the newest rows, and their numbers stay") {
    History history(3);
    for (const auto* words : {U"one", U"two", U"three", U"four"}) history.add(line(words));
    CHECK(history.first() == 1);
    CHECK(history.end() == 4);
    CHECK(text_of(history.row(2)) == "three");
    CHECK(text_of(*history.take()) == "four");
    CHECK(history.end() == 3);
    history.clear();
    CHECK(history.first() == 3);
    CHECK_FALSE(history.take());
}

TEST_CASE("the history breaks its long rows anew, and follows the row somebody looks at") {
    History history(100);
    history.add(line(U"first"));
    history.add(line(U"abcdef"));
    history.add(line(U"ghij", {}, true));
    history.add(line(U"last"));

    CHECK(history.set_columns(6, 4, 3) == 5);
    CHECK(all(history) == "firs|t|abcd|efgh|ij|last|");
    CHECK(history.set_columns(4, 20, 5) == 2);
    CHECK(all(history) == "first|abcdefghij|last|");
    CHECK(history.set_columns(20, 30, 7) == 7); // a row on the screen below
}

TEST_CASE("the history stays small when all its rows get shorter") {
    History history(4);
    for (int i = 0; i < 4; ++i) history.add(line(U"abcdef"));
    (void)history.set_columns(6, 2, 0);
    CHECK(history.end() - history.first() == 4);
    CHECK(all(history) == "ef|ab|cd|ef|");
}
