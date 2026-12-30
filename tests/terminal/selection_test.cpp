#include "terminal/selection.hpp"

#include <doctest/doctest.h>

using namespace guoi::terminal;

namespace {

using Step = Selection::Step;

std::string word(const Screen& screen, Place place) { return words_in(screen, word_at(screen, place)); }
std::string words(const Screen& screen, const Selection& selection) { return words_in(screen, selection.range()); }

} // namespace

TEST_CASE("a double click takes what people copy: words, paths, addresses, options") {
    Screen screen({60, 8});
    screen.feed("error in src/shop/prices.py:12: no such name (see a.b)\r\n");
    screen.feed("--no-color=never https://example.org/a?b=1#c, \"it's\"\r\n");
    screen.feed("│ table │ été │ 日本語 text\r\n");
    CHECK(word(screen, {0, 0}) == "error");
    CHECK(word(screen, {0, 12}) == "src/shop/prices.py:12");
    CHECK(word(screen, {0, 51}) == "a.b");
    CHECK(word(screen, {1, 3}) == "--no-color=never");
    CHECK(word(screen, {1, 30}) == "https://example.org/a?b=1#c");
    CHECK(word(screen, {1, 48}) == "it");
    CHECK(word(screen, {2, 3}) == "table");
    CHECK(word(screen, {2, 11}) == "été");
    CHECK(word(screen, {2, 16}) == "日本語");
    CHECK(word(screen, {2, 17}) == "日本語"); // the other half of the sign
    CHECK(word(screen, {2, 0}) == "│");
    CHECK(word(screen, {0, 5}).empty()); // a space
    CHECK(word(screen, {5, 5}).empty()); // nothing at all
}

TEST_CASE("words and lines go on where the screen was too narrow for them") {
    Screen screen({10, 6});
    screen.feed("one two-three-four five\r\nsix\r\n");
    CHECK(word(screen, {0, 6}) == "two-three-four");
    CHECK(word(screen, {1, 2}) == "two-three-four");
    CHECK(line_at(screen, {1, 3}) == Range{{0, 0}, {2, 10}});
    CHECK(words_in(screen, line_at(screen, {1, 3})) == "one two-three-four five");
    CHECK(words_in(screen, line_at(screen, {3, 0})) == "six");
    CHECK(words_in(screen, {{0, 0}, {3, 10}}) == "one two-three-four five\nsix");
}

TEST_CASE("dragging selects from sign to sign in both directions") {
    Screen screen({20, 5});
    screen.feed("alpha beta\r\ngamma delta\r\n");
    Selection selection;
    selection.begin(screen, {0, 6}, Step::signs);
    CHECK(selection.empty());
    selection.drag_to(screen, {1, 5});
    CHECK(words(screen, selection) == "beta\ngamma");
    selection.drag_to(screen, {0, 2});
    CHECK(words(screen, selection) == "pha");
    selection.drag_to(screen, {0, 6});
    CHECK(selection.empty());
}

TEST_CASE("dragging after a double or a triple click goes on in words and lines") {
    Screen screen({20, 5});
    screen.feed("alpha beta gamma\r\ndelta eps\r\nlast\r\n");
    Selection selection;
    selection.begin(screen, {0, 7}, Step::words);
    CHECK(words(screen, selection) == "beta");
    selection.drag_to(screen, {0, 12});
    CHECK(words(screen, selection) == "beta gamma");
    selection.drag_to(screen, {0, 1});
    CHECK(words(screen, selection) == "alpha beta");
    selection.begin(screen, {1, 2}, Step::lines);
    CHECK(words(screen, selection) == "delta eps");
    selection.drag_to(screen, {2, 0});
    CHECK(words(screen, selection) == "delta eps\nlast");
}

TEST_CASE("a wide sign is selected whole or not at all") {
    Screen screen({20, 5});
    screen.feed("a日b\r\n");
    Selection selection;
    selection.begin(screen, {0, 2}, Step::signs); // in the middle of it
    selection.drag_to(screen, {0, 4});
    CHECK(words(screen, selection) == "日b");
    selection.begin(screen, {0, 0}, Step::signs);
    selection.drag_to(screen, {0, 2});
    CHECK(words(screen, selection) == "a日");
}

TEST_CASE("Shift and a click move the nearer end") {
    Screen screen({30, 5});
    screen.feed("one two three four\r\n");
    Selection selection;
    selection.begin(screen, {0, 5}, Step::words);
    selection.extend_to(screen, {0, 13});
    CHECK(words(screen, selection) == "two three");
    selection.extend_to(screen, {0, 0});
    CHECK(words(screen, selection) == "one two three");
}

TEST_CASE("a selection stays on its words, until a program writes over them") {
    Screen screen({20, 4});
    screen.feed("keep this\r\nand that\r\n> ");
    Selection selection;
    selection.select(screen, {{0, 0}, {1, 8}});
    screen.feed("typing");
    selection.check(screen);
    CHECK(words(screen, selection) == "keep this\nand that");
    screen.feed("\r\n1\r\n2\r\n3\r\n4\r\n5\r\n");
    selection.check(screen);
    CHECK(screen.screen_row() > 1); // both rows are in the history now
    CHECK(words(screen, selection) == "keep this\nand that");
    selection.select(screen, {{screen.end_row() - 2, 0}, {screen.end_row() - 2, 5}});
    CHECK(words(screen, selection) == "5");
    screen.feed("\x1b[A6");
    selection.check(screen);
    CHECK(selection.empty());
}

TEST_CASE("a selection whose rows have left the history is just shorter") {
    Screen screen({20, 2}, 3);
    screen.feed("1\r\n2\r\n3");
    Selection selection;
    selection.select(screen, {{0, 0}, {2, 5}});
    CHECK(words(screen, selection) == "1\n2\n3");
    screen.feed("\r\n4\r\n5\r\n6");
    selection.check(screen);
    CHECK(words(screen, selection) == "2\n3");
}
