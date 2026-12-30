// What a new size does to the words of a terminal.
#include "terminal/screen.hpp"
#include "terminal/screen_words.hpp"

#include <doctest/doctest.h>

#include <random>
#include <string>
#include <string_view>

using namespace guoi::terminal;
using guoi::test::everything;
using guoi::test::on_screen;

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

TEST_CASE("a prompt of any length survives any new size, with every word above it") {
    std::mt19937 dice(11);
    const auto between = [&dice](int from, int to) { return from + static_cast<int>(dice() % static_cast<unsigned>(to - from + 1)); };
    const auto without_breaks = [](std::string rows) {
        std::erase(rows, '|');
        return rows;
    };
    for (int round = 0; round < 40; ++round) {
        // Six rows at least, so that the whole prompt has room at any width.
        Screen screen({between(12, 50), between(6, 12)});
        std::string output;
        for (int line = 0; line < 8; ++line) {
            const std::string words(static_cast<std::size_t>(between(1, 70)), static_cast<char>('a' + line));
            screen.feed(words + "\r\n");
            output += words;
        }
        const std::string prompt(static_cast<std::size_t>(between(1, 60)), '$');
        screen.feed(prompt);
        for (int step = 0; step < 10; ++step) {
            const int up = (static_cast<int>(prompt.size()) - 1) / screen.size().columns;
            screen.resize_at_prompt({between(12, 50), between(6, 12)});
            screen.feed("\r" + (up > 0 ? "\x1b[" + std::to_string(up) + "A" : std::string()) + "\x1b[J" + prompt);
            CAPTURE(round);
            CAPTURE(step);
            REQUIRE(without_breaks(everything(screen)) == output + prompt);
        }
    }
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
