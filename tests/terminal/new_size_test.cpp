// What a new size does to the words of a terminal.
#include "terminal/screen.hpp"
#include "terminal/screen_words.hpp"

#include <doctest/doctest.h>

#include <random>
#include <string>
#include <string_view>
#include <vector>

using namespace guoi::terminal;
using guoi::test::everything;
using guoi::test::on_screen;

namespace {

// The lines as they were written, however many rows each of them takes. What is
// copied out of the terminal has its line breaks at the same places.
std::vector<std::string> lines(const Screen& screen) {
    std::vector<std::string> out;
    for (auto number = screen.first_row(); number < screen.end_row(); ++number) {
        const Line row = screen.row(number);
        if (row.continues && !out.empty()) out.back() += whole_text_of(row);
        else out.push_back(whole_text_of(row));
    }
    while (!out.empty() && out.back().empty()) out.pop_back();
    return out;
}

// Rows with nothing in them behind the caret, while older ones are hidden above.
std::int64_t wasted_rows(const Screen& screen) {
    return screen.screen_row() == screen.first_row() ? 0 : screen.end_row() - 1 - screen.caret().row;
}

struct Dice {
    std::mt19937 engine;
    int operator()(int from, int to) { return from + static_cast<int>(engine() % static_cast<unsigned>(to - from + 1)); }
};

} // namespace

TEST_CASE("a long line stays one line when the width changes") {
    Screen screen({10, 4});
    screen.feed("abcdefghijklmnopqrstuvwxyz\r\nend");
    CHECK(on_screen(screen) == "abcdefghij|klmnopqrst|uvwxyz|end|");
    CHECK(screen.row(1).continues);
    screen.resize({15, 4});
    CHECK(on_screen(screen) == "abcdefghijklmno|pqrstuvwxyz|end|");
    screen.resize({30, 4});
    CHECK(on_screen(screen) == "abcdefghijklmnopqrstuvwxyz|end|");
    CHECK(screen.caret().row == screen.screen_row() + 1);
}

TEST_CASE("a line that is half above the screen survives a new size") {
    for (const Size size : {Size{12, 4}, Size{12, 8}, Size{7, 4}, Size{40, 9}, Size{4, 2}}) {
        CAPTURE(size.columns);
        Screen screen({10, 4});
        screen.feed("abcdefghijklmnopqrstuvwxyz\r\none\r\ntwo");
        CHECK(screen.screen_row() == 1);
        screen.resize(size);
        std::string letters;
        for (const char c : everything(screen)) {
            if (c != '|') letters += c;
        }
        CHECK(letters == "abcdefghijklmnopqrstuvwxyzonetwo");
        CHECK(text_of(screen.row(screen.caret().row)).ends_with(size.columns < 3 ? "o" : "two"));
    }
}

TEST_CASE("every line is one line still, after any number of new sizes") {
    Dice between{std::mt19937(7)};
    for (int round = 0; round < 60; ++round) {
        Screen screen({between(8, 60), between(3, 14)});
        std::vector<std::string> written;
        for (int line = 0; line < 12; ++line) {
            written.emplace_back(static_cast<std::size_t>(between(1, 70)), static_cast<char>('a' + line));
            screen.feed(written.back() + "\r\n");
        }
        written.emplace_back("end");
        screen.feed("end");
        for (int step = 0; step < 12; ++step) {
            screen.resize({between(8, 60), between(3, 14)});
            CAPTURE(round);
            CAPTURE(step);
            REQUIRE(lines(screen) == written);
            REQUIRE(text_of(screen.row(screen.caret().row)) == "end");
            REQUIRE(wasted_rows(screen) == 0);
        }
    }
}

TEST_CASE("a terminal that was narrow for a moment shows the same rows again") {
    Screen screen({40, 9});
    for (char sign = 'a'; sign < 'h'; ++sign) screen.feed(std::string(55, sign) + "\r\n");
    screen.feed("end");
    const std::string before = on_screen(screen);
    CHECK(before.starts_with("ddddd"));
    for (const int columns : {23, 17, 31, 40}) {
        screen.resize({columns, 9});
        CAPTURE(columns);
        CHECK(screen.caret().row == screen.end_row() - 1);
    }
    CHECK(on_screen(screen) == before);
}

TEST_CASE("a screen somebody emptied stays empty at a new width") {
    Screen screen({20, 6});
    for (int i = 0; i < 9; ++i) screen.feed("old row " + std::to_string(i) + "\r\n");
    screen.feed("\x1b[H\x1b[2J$ ls"); // what a shell sends at Ctrl+L
    for (const int columns : {12, 30, 8, 20}) {
        screen.resize({columns, 6});
        CHECK(on_screen(screen) == "$ ls|");
        CHECK(screen.caret().row == screen.screen_row());
    }
}

TEST_CASE("a screen emptied in the middle of a long line stays empty at a new width") {
    Screen screen({20, 4});
    screen.feed(std::string(90, 'a') + "\r\nend"); // begins two rows above the screen
    REQUIRE(screen.row(screen.screen_row()).continues);
    screen.feed("\x1b[H\x1b[2J$ ls");
    for (const int columns : {12, 30, 8, 20}) {
        CAPTURE(columns);
        screen.resize_at_prompt({columns, 4});
        CHECK(on_screen(screen) == "$ ls|");
        CHECK(lines(screen) == std::vector<std::string>{std::string(40, 'a'), "$ ls"});
    }
}

TEST_CASE("a row that is full to its last cell leaves the caret of the next one alone") {
    for (const int columns : {5, 7, 12, 30}) {
        CAPTURE(columns);
        Screen screen({10, 6});
        screen.feed("==========\r\n$ ls");
        screen.resize({columns, 6});
        CHECK(text_of(screen.row(screen.caret().row)) == "$ ls");
        CHECK(screen.caret().cell == 4);
    }
}

TEST_CASE("a prompt in two rows is drawn again in its place, and takes nothing with it") {
    // What zsh and bash send after a new width: up by the rows the prompt had
    // before, and everything from there on anew.
    static constexpr std::string_view kBack[] = {"\r\r\x1b[A\x1b[J", "\r\x1b[K\r\x1b[A\x1b[K\r"};
    const std::string prompt = "a-folder-with-a-long-name $";
    for (const std::string_view back : kBack) {
        CAPTURE(back.size());
        const auto drawn_again = [&](Screen& screen, int columns) {
            screen.resize_at_prompt({columns, 8});
            screen.feed(std::string(back) + prompt);
            return everything(screen);
        };
        Screen wider({20, 8});
        wider.feed("hello\r\n" + prompt);
        CHECK(everything(wider) == "hello|a-folder-with-a-long|-name $|");
        CHECK(drawn_again(wider, 26) == "hello|a-folder-with-a-long-name|$|");
        CHECK(drawn_again(wider, 40) == "hello|a-folder-with-a-long-name $|");

        Screen narrower({20, 8});
        narrower.feed("hello\r\n" + prompt);
        CHECK(drawn_again(narrower, 12) == "hello|a-folder-wit|h-a-long-nam|e $|");

        Screen twice({20, 8}); // before the shell comes to it
        twice.feed("hello\r\n" + prompt);
        twice.resize_at_prompt({17, 8});
        CHECK(drawn_again(twice, 12) == "hello|a-folder-wit|h-a-long-nam|e $|");
    }
}

TEST_CASE("a prompt of any length survives any new size, with every line above it") {
    Dice between{std::mt19937(11)};
    for (int round = 0; round < 40; ++round) {
        // Six rows at least, so that the whole prompt has room at any width.
        Screen screen({between(12, 50), between(6, 12)});
        std::vector<std::string> written;
        for (int line = 0; line < 8; ++line) {
            written.emplace_back(static_cast<std::size_t>(between(1, 70)), static_cast<char>('a' + line));
            screen.feed(written.back() + "\r\n");
        }
        const std::string prompt(static_cast<std::size_t>(between(1, 60)), '$');
        written.push_back(prompt);
        screen.feed(prompt);
        for (int step = 0; step < 10; ++step) {
            const int up = (static_cast<int>(prompt.size()) - 1) / screen.size().columns;
            screen.resize_at_prompt({between(12, 50), between(6, 12)});
            screen.feed("\r" + (up > 0 ? "\x1b[" + std::to_string(up) + "A" : std::string()) + "\x1b[J" + prompt);
            CAPTURE(round);
            CAPTURE(step);
            REQUIRE(lines(screen) == written);
            // What the prompt gives back when it needs fewer rows stays free, five at most.
            const int rows = (static_cast<int>(prompt.size()) - 1) / screen.size().columns + 1;
            REQUIRE(wasted_rows(screen) + rows <= 5);
        }
    }
}

TEST_CASE("a long line in Python's own editor is drawn again in its place") {
    // Each of its rows but the last ends with a backslash, and none tells that it
    // goes on in the next. At a new width it writes only what is different, by
    // the rows it had before. Recorded from Python 3.14, without the colours.
    const auto start = [](Screen& screen) {
        screen.feed("hello\r\n>>> abcdefghijklmno\x1b[19D\n\x1b[1A>>> abcdefghijklmno\\\x1b[20D\x1b[1Bpqrstuvwxyz");
        CHECK(everything(screen) == "hello|>>> abcdefghijklmno\\|pqrstuvwxyz|");
    };
    constexpr std::string_view kFrom20To12 = "\x1b[11D\n\x1b[2A\x1b[K>>> abcdefg\\\x1b[12D\x1b[1Bhijklmnopqr\\\x1b[12D\x1b[1Bstuvwxyz";
    constexpr std::string_view kFrom12To26 = "\x1b[8D\x1b[2A>>> abcdefghijklmnopqrstu\\\x1b[26D\x1b[1B\x1b[Kvwxyz\x1b[5D\x1b[1B\x1b[K\x1b[5C\x1b[1A";
    constexpr std::string_view kFrom26To12 = "\x1b[5D\n\x1b[2A\x1b[K>>> abcdefg\\\x1b[12D\x1b[1Bhijklmnopqr\\\x1b[12D\x1b[1Bstuvwxyz";
    const std::string narrow = "hello|>>> abcdefg\\|hijklmnopqr\\|stuvwxyz|";
    Screen screen({20, 8});
    start(screen);
    screen.resize_at_prompt({12, 8});
    screen.feed(kFrom20To12);
    CHECK(everything(screen) == narrow);
    screen.resize_at_prompt({26, 8});
    screen.feed(kFrom12To26);
    CHECK(everything(screen) == "hello|>>> abcdefghijklmnopqrstu\\|vwxyz|");
    // An edge that is pulled: several widths until Python comes to it.
    for (const int columns : {22, 17, 12}) screen.resize_at_prompt({columns, 8});
    screen.feed(kFrom26To12);
    CHECK(everything(screen) == narrow);
}

TEST_CASE("git can clear its hint after a new size in the editor it opened") {
    Screen screen({60, 4});
    screen.feed("$ git commit\r\nhint: Waiting for your editor to close the file... ");
    screen.feed("\x1b[?1049h\x1b[Hfile");
    screen.resize_at_prompt({30, 4});
    screen.feed("\x1b[?1049l\r\x1b[K");
    CHECK(everything(screen) == "$ git commit|");
}

TEST_CASE("a higher screen takes rows back, a lower one gives them away") {
    Screen screen({20, 3});
    screen.feed("one\r\ntwo\r\nthree\r\nfour\r\nfive");
    CHECK(on_screen(screen) == "three|four|five|");
    screen.resize({20, 5});
    CHECK(on_screen(screen) == "one|two|three|four|five|");
    CHECK(screen.screen_row() == 0);
    screen.resize({20, 2});
    CHECK(on_screen(screen) == "four|five|");
    CHECK(text_of(screen.row(1)) == "two");
}

TEST_CASE("a new size while a program fills the screen") {
    Screen screen({20, 4});
    for (int i = 0; i < 8; ++i) screen.feed("row " + std::to_string(i) + "\r\n");
    screen.feed("$ vim");
    screen.feed("\x1b[?1049h\x1b[Hfile\r\n~\r\n~\r\n~");
    SUBCASE("higher") {
        screen.resize({20, 6});
        screen.feed("\x1b[?1049l");
        CHECK(on_screen(screen) == "row 3|row 4|row 5|row 6|row 7|$ vim|");
    }
    SUBCASE("lower") {
        screen.resize({20, 2});
        CHECK(text_of(screen.row(6)) == "row 6"); // of the shell, not of the program
        screen.feed("\x1b[?1049l");
        CHECK(on_screen(screen) == "row 7|$ vim|");
    }
    CHECK(text_of(screen.row(screen.caret().row)) == "$ vim");
    CHECK(screen.caret().cell == 5);
    screen.feed("!");
    CHECK(everything(screen) == "row 0|row 1|row 2|row 3|row 4|row 5|row 6|row 7|$ vim!|");
}
