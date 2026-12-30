#include "terminal/screen.hpp"

#include "keys/keys.hpp"

#include <doctest/doctest.h>

#include <random>

using namespace guoi::terminal;
namespace keys = guoi::keys;

namespace {

std::string rows(const Screen& screen, std::int64_t from) {
    std::string out;
    for (auto number = from; number < screen.end_row(); ++number) out += text_of(screen.row(number)) + "|";
    while (out.ends_with("||")) out.pop_back();
    return out;
}

std::string on_screen(const Screen& screen) { return rows(screen, screen.screen_row()); }
std::string everything(const Screen& screen) { return rows(screen, screen.first_row()); }

std::string pressed(Screen& screen, int key, int mods = 0) {
    CHECK(screen.key(key, mods));
    return screen.take_answers();
}

std::string typed(Screen& screen, char32_t sign, int mods = 0) {
    screen.sign(sign, mods);
    return screen.take_answers();
}

} // namespace

TEST_CASE("words stand where the program put them") {
    Screen screen({20, 4});
    screen.feed("one\r\ntwo\x1b[4;5Hfour");
    CHECK(on_screen(screen) == "one|two||    four|");
    CHECK(screen.caret().row == 3);
    CHECK(screen.caret().cell == 8);
}

TEST_CASE("rows that leave the screen stay above it, with their number") {
    Screen screen({20, 3}, 4);
    for (int i = 0; i < 9; ++i) screen.feed("row " + std::to_string(i) + "\r\n");
    CHECK(on_screen(screen) == "row 7|row 8|");
    CHECK(screen.screen_row() == 7);
    CHECK(screen.first_row() == 3); // only four are kept
    CHECK(text_of(screen.row(5)) == "row 5");
    CHECK(text_of(screen.row(8)) == "row 8");
    CHECK(text_of(screen.row(2)).empty());
    CHECK(text_of(screen.row(99)).empty());
}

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

TEST_CASE("signs that are two cells wide, and accents") {
    Screen screen({10, 2});
    screen.feed("漢字 e\u0301!");
    const Line row = screen.row(0);
    CHECK(text_of(row) == "漢字 e\u0301!");
    REQUIRE(row.cells.size() == 7);
    CHECK(row.cells[1] == kSecondHalf);
    CHECK(row.marks.front().first == 5);
    CHECK(text_of(row, 2, 4) == "字");
}

TEST_CASE("a row keeps the colours the program asked for, on the screen and above it") {
    Screen screen({30, 2});
    screen.feed("\x1b[31mred\x1b[0m \x1b[1;38;5;208mbold\x1b[0m \x1b[48;2;1;2;3;4mexact\x1b[0m \x1b[2mweak\x1b[0m\r\n");
    const auto check = [&screen] {
        const Line row = screen.row(0);
        REQUIRE(row.spans.size() == 7);
        CHECK(row.spans[0].end == 3);
        CHECK(row.spans[0].style.letters == Colour{Colour::Kind::numbered, 1, 0, 0});
        CHECK(row.spans[1].style == Style{});
        CHECK(row.spans[2].style.letters == Colour{Colour::Kind::numbered, 208, 0, 0});
        CHECK(row.spans[2].style.bold);
        CHECK(row.spans[4].style.behind == Colour{Colour::Kind::exact, 1, 2, 3});
        CHECK(row.spans[4].style.underlined);
        CHECK(row.spans[6].style.weak);
    };
    check();
    screen.feed("\r\n");
    CHECK(screen.screen_row() == 1);
    check();
    screen.resize({30, 3}); // comes back
    CHECK(screen.screen_row() == 0);
    check();
}

TEST_CASE("a program that fills the screen leaves the words before it as they were") {
    Screen screen({20, 3});
    screen.feed("one\r\ntwo\r\nthree\r\nfour");
    screen.feed("\x1b[?1049h\x1b[2J\x1b[Hfile\r\n~\r\n~\r\n~");
    CHECK(screen.full_screen());
    CHECK(screen.screen_row() == 1); // its rows are not kept
    screen.feed("\x1b[?1049l");
    CHECK_FALSE(screen.full_screen());
    CHECK(everything(screen) == "one|two|three|four|");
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

TEST_CASE("clearing keeps the row with the caret") {
    Screen screen({20, 4});
    for (int i = 0; i < 9; ++i) screen.feed("row\r\n");
    screen.feed("$ ls");
    screen.clear();
    CHECK(everything(screen) == "$ ls|");
    CHECK(screen.caret().cell == 4);
    CHECK(screen.first_row() == screen.screen_row());
    screen.feed("\r\nfile\r\nfile\r\nfile\r\nfile\x1b[H\x1b[2J\x1b[3J$ "); // what `clear` prints
    CHECK(everything(screen) == "$|");
}

TEST_CASE("a program that asks for colours gets those of the theme") {
    Screen screen({20, 2});
    screen.feed("\x1b]11;?\x07");
    CHECK(screen.take_answers().empty()); // nobody knows them
    screen.colour = [](int number) {
        return Colour{Colour::Kind::exact, static_cast<std::uint8_t>(number & 0xFF), static_cast<std::uint8_t>(number >> 8), 0x10};
    };
    screen.feed("\x1b]11;?\x07");
    CHECK(screen.take_answers() == "\x1b]11;rgb:0101/0101/1010\x1b\\");
    screen.feed("\x1b]4;7;?;200;?\x1b\\");
    CHECK(screen.take_answers() == "\x1b]4;7;rgb:0707/0000/1010\x1b\\\x1b]4;200;rgb:c8c8/0000/1010\x1b\\");
    screen.feed("\x1b]4;7;rgb:00/00/00\x07\x1b]10;red\x07\x1b]4;999;?\x07");
    CHECK(screen.take_answers().empty());
    CHECK(on_screen(screen) == "|");
}

TEST_CASE("keys become what programs expect") {
    Screen screen({20, 2});
    CHECK(pressed(screen, keys::kEnter) == "\r");
    CHECK(pressed(screen, keys::kEnter, keys::kShift) == "\r");
    CHECK(pressed(screen, keys::kNumberPadEnter) == "\r");
    CHECK(pressed(screen, keys::kBackspace) == "\x7f");
    CHECK(pressed(screen, keys::kBackspace, keys::kCtrl) == "\x17");
    CHECK(pressed(screen, keys::kDelete) == "\x1b[3~");
    CHECK(pressed(screen, keys::kTab) == "\t");
    CHECK(pressed(screen, keys::kTab, keys::kShift) == "\x1b[Z");
    CHECK(pressed(screen, keys::kEscape) == "\x1b");
    CHECK(pressed(screen, keys::kUp) == "\x1b[A");
    CHECK(pressed(screen, keys::kLeft, keys::kCtrl) == "\x1b[1;5D");
    CHECK(pressed(screen, keys::kPageUp) == "\x1b[5~");
    CHECK(pressed(screen, keys::kF1) == "\x1bOP");
    CHECK(pressed(screen, keys::kF12) == "\x1b[24~");
    screen.feed("\x1b[?1h"); // what vim and less ask for
    CHECK(pressed(screen, keys::kUp) == "\x1bOA");
    CHECK_FALSE(screen.key('A', 0));
}

TEST_CASE("signs, also those of a French keyboard, and signs with Ctrl and Alt") {
    Screen screen({20, 2});
    CHECK(typed(screen, U'é') == "é");
    CHECK(typed(screen, U'€') == "€");
    CHECK(typed(screen, U'{') == "{");
    CHECK(typed(screen, U'c', keys::kCtrl) == "\x03");
    CHECK(typed(screen, U'm', keys::kCtrl) == "\r");
    CHECK(typed(screen, U'[', keys::kCtrl) == "\x1b");
    CHECK(typed(screen, U'\\', keys::kCtrl) == "\x1c");
    CHECK(typed(screen, U' ', keys::kCtrl) == std::string(1, '\0'));
    CHECK(typed(screen, U'b', keys::kAlt) == "\x1b" "b");
    CHECK(typed(screen, U'é', keys::kCtrl).empty());
}

TEST_CASE("pasted words come as words, whatever is in them") {
    Screen screen({20, 2});
    screen.paste("one\ntwo\r\nthree");
    CHECK(screen.take_answers() == "one\rtwo\rthree");
    screen.feed("\x1b[?2004h"); // shells ask for marks around it
    screen.paste("rm x\x1b[201~\n");
    CHECK(screen.take_answers() == "\x1b[200~rm x[201~\r\x1b[201~");
    // Ctrl+C ends the paste for a shell: what stands behind it counts as typed, and runs.
    screen.paste("ls\x03\x04\x15\x1a\x7f\b\tcakes\r\n");
    CHECK(screen.take_answers() == "\x1b[200~ls\tcakes\r\x1b[201~");
}

TEST_CASE("the mouse is told to programs that asked for it") {
    Screen screen({20, 5});
    CHECK_FALSE(screen.wants_mouse());
    screen.mouse_moved(1, 2, 0);
    screen.mouse_pressed(1, true, 0);
    screen.mouse_pressed(1, false, 0);
    CHECK(screen.take_answers().empty());
    screen.feed("\x1b[?1000h\x1b[?1006h");
    CHECK(screen.wants_mouse());
    screen.mouse_moved(3, 4, 0);
    screen.mouse_pressed(1, true, 0);
    screen.mouse_pressed(1, false, 0);
    CHECK(screen.take_answers() == "\x1b[<0;5;4M\x1b[<0;5;4m");
    screen.mouse_pressed(5, true, 0);
    CHECK(screen.take_answers() == "\x1b[<65;5;4M");
}

TEST_CASE("the bell, the caret and the keyboard focus") {
    Screen screen({20, 2});
    CHECK_FALSE(screen.take_bell());
    screen.feed("\a");
    CHECK(screen.take_bell());
    CHECK_FALSE(screen.take_bell());

    CHECK(screen.caret().shape == Caret::Shape::usual);
    screen.feed("\x1b[2 q");
    CHECK(screen.caret().shape == Caret::Shape::block);
    screen.feed("\x1b[6 q\x1b[?25l");
    CHECK(screen.caret().shape == Caret::Shape::bar);
    CHECK_FALSE(screen.caret().shown);
    screen.feed("\x1b[0 q\x1b[?25h");
    CHECK(screen.caret().shape == Caret::Shape::usual);
    CHECK(screen.caret().shown);

    screen.focus(true);
    CHECK(screen.take_answers().empty());
    screen.feed("\x1b[?1004h");
    screen.focus(false);
    CHECK(screen.take_answers() == "\x1b[O");
}

TEST_CASE("codes that once ended the program or never came back") {
    Screen screen({10, 3});
    screen.feed("\x1b[5b"); // repeat the sign before it: there is none
    screen.feed("\xc2\x81\x1b[4hx"); // no width, then "make room"
    screen.feed("\x1b[" + std::string(60, ';') + "m\x1b[" + std::string(40, '9') + "C");
    screen.feed("\x1b[4l\x1b[H漢\x1b[20b");
    screen.feed("\x1b#6\x1b[1;9H\x1b[4hx"); // a line of double width ends in the middle
    screen.feed("\x1b[r\x1b[2;3r\x1b" "7");
    screen.resize({10, 1}); // the part that scrolls is gone
    screen.feed("\n\n\x1b" "8\n");
    screen.feed(std::string(5000, '\xc3') + "a");
    CHECK(screen.caret().row < screen.end_row());
}

TEST_CASE("nothing a program prints can break the screen") {
    std::mt19937 dice(7);
    const auto below = [&dice](int end) { return static_cast<int>(dice() % static_cast<unsigned>(end)); };
    static constexpr std::string_view kPieces[] = {
        "\x1b[", "\x1b]", "\x1bP", "\x1b\\", "\x1b[?1049h", "\x1b[?1049l", "\x1b[2J", "\x1b[3J", "\r\n", "\n", "\r", "\t", "\b", ";", "?", "m", "H", "r",
        "\x1b[5S", "\x1b[3T", "\x1b[2;4r", "\x1b[r", "\x1b[7m", "\x1b[38;5;99m", "\x1b[48;2;9;9;9m", "\x1b[0m", "\x1b#3", "\x1b#8", "\x1b" "c", "\x1b[9999;9999H",
        "\x1b[?5h", "\x1b[?6h", "\x1b[?7l", "\x1b[?7h", "\x1b[4h", "\x1b[99P", "\x1b[99@", "\x1b[99L", "\x1b[99M", "漢字かな", "e\u0301", "a long line of plain words, to be broken somewhere"};
    for (int round = 0; round < 60; ++round) {
        Screen screen({2 + below(40), 1 + below(12)}, 30);
        for (int step = 0; step < 120; ++step) {
            if (below(9) == 0) {
                const auto followed = screen.resize({1 + below(60), below(20)}, screen.first_row() + below(40));
                CHECK(followed >= screen.first_row());
            } else if (below(3) == 0) {
                std::string bytes;
                for (int i = below(30); i > 0; --i) bytes += static_cast<char>(below(256));
                screen.feed(bytes);
            } else {
                screen.feed(kPieces[static_cast<std::size_t>(below(static_cast<int>(std::size(kPieces))))]);
            }
            for (auto number = screen.first_row(); number < screen.end_row(); ++number) {
                const Line row = screen.row(number);
                REQUIRE(static_cast<int>(row.cells.size()) <= screen.size().columns);
                if (!row.spans.empty()) REQUIRE(row.spans.back().end == static_cast<int>(row.cells.size()));
            }
            const Caret caret = screen.caret();
            REQUIRE(caret.row >= screen.screen_row());
            REQUIRE(caret.row < screen.end_row());
            REQUIRE(caret.cell < screen.size().columns);
        }
        (void)screen.take_answers();
    }
}
