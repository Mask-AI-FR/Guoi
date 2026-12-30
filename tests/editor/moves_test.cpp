#include "editor/hands.hpp"

#include <doctest/doctest.h>

using guoi::editor::Options;
using guoi::test::Hands;
namespace keys = guoi::keys;

TEST_CASE("arrows step over whole characters and from line to line") {
    Hands hands("¦e\u0301x\ny");
    hands.press(keys::kRight);
    CHECK(hands.shows() == "e\u0301¦x\ny");
    hands.press(keys::kRight, 0, 2);
    CHECK(hands.shows() == "e\u0301x\n¦y");
    hands.press(keys::kLeft);
    CHECK(hands.shows() == "e\u0301x¦\ny");
}

TEST_CASE("up and down remember the column through a short line") {
    Hands hands("long line¦\nab\nanother one");
    hands.press(keys::kDown);
    CHECK(hands.shows() == "long line\nab¦\nanother one");
    hands.press(keys::kDown);
    CHECK(hands.shows() == "long line\nab\nanother o¦ne");
    hands.press(keys::kUp, 0, 2);
    CHECK(hands.shows() == "long line¦\nab\nanother one");
}

TEST_CASE("up on the first line goes to its start, down on the last to its end") {
    Hands hands("ab¦c");
    hands.press(keys::kUp);
    CHECK(hands.shows() == "¦abc");
    hands.press(keys::kDown);
    CHECK(hands.shows() == "abc¦");
}

TEST_CASE("an arrow without Shift leaves a selection at its side") {
    Hands left("a«bc¦d");
    left.press(keys::kLeft);
    CHECK(left.shows() == "a¦bcd");
    Hands right("a¦bc»d");
    right.press(keys::kRight);
    CHECK(right.shows() == "abc¦d");
}

TEST_CASE("Shift selects, also backwards over the start") {
    Hands hands("one t¦wo");
    hands.press(keys::kRight, keys::kShift);
    CHECK(hands.shows() == "one t«w¦o");
    hands.press(keys::kLeft, keys::kShift, 2);
    CHECK(hands.shows() == "one ¦t»wo");
    hands.press(keys::kHome, keys::kShift);
    CHECK(hands.shows() == "¦one t»wo");
}

TEST_CASE("Ctrl jumps from word to word") {
    Hands hands("¦one.two  three");
    hands.press(keys::kRight, keys::kCtrl);
    CHECK(hands.shows() == "one¦.two  three");
    hands.press(keys::kEnd);
    hands.press(keys::kLeft, keys::kCtrl);
    CHECK(hands.shows() == "one.two  ¦three");
    hands.press(keys::kLeft, keys::kCtrl);
    CHECK(hands.shows() == "one.¦two  three");
}

TEST_CASE("Home goes to the first letter, then to the edge") {
    Hands hands("    call()¦");
    hands.press(keys::kHome);
    CHECK(hands.shows() == "    ¦call()");
    hands.press(keys::kHome);
    CHECK(hands.shows() == "¦    call()");
    hands.press(keys::kHome);
    CHECK(hands.shows() == "    ¦call()");
}

TEST_CASE("Ctrl+Home and Ctrl+End go to the ends of the text and scroll there") {
    std::string lines;
    for (int i = 0; i < 200; ++i) lines += "line\n";
    Hands hands(lines);
    hands.press(keys::kEnd, keys::kCtrl);
    CHECK(hands.view.caret().line == 200);
    hands.build();
    CHECK(hands.scrolled() > 3000);
    hands.press(keys::kHome, keys::kCtrl);
    hands.build();
    CHECK(hands.view.caret().line == 0);
    CHECK(hands.scrolled() == 0);
}

TEST_CASE("Page Down moves by about a window") {
    std::string lines;
    for (int i = 0; i < 200; ++i) lines += "line\n";
    Hands hands(lines);
    hands.press(keys::kPageDown);
    const int line = hands.view.caret().line;
    CHECK(line > 14);
    CHECK(line < 21);
    hands.press(keys::kPageUp);
    CHECK(hands.view.caret().line == 0);
}

TEST_CASE("Ctrl+Down scrolls by a line and leaves the caret") {
    std::string lines;
    for (int i = 0; i < 200; ++i) lines += "line\n";
    Hands hands(lines);
    hands.press(keys::kDown, keys::kCtrl);
    hands.build();
    CHECK(hands.scrolled() == 21);
    CHECK(hands.view.caret().line == 0);
}

TEST_CASE("cursors that meet become one, and Escape keeps the last") {
    Hands meet("a¦b¦");
    meet.press(keys::kHome);
    CHECK(meet.shows() == "¦ab");
    Hands escape("a¦\nb¦\n«c¦");
    escape.press(keys::kEscape);
    CHECK(escape.shows() == "a\nb\n«c¦");
    escape.press(keys::kEscape);
    CHECK(escape.shows() == "a\nb\nc¦");
}

TEST_CASE("in long lines that go on below, up and down follow the screen") {
    std::string line;
    for (int i = 0; i < 40; ++i) line += "word ";
    Hands hands("¦" + line, "a.txt", Options{.wrap = true});
    hands.press(keys::kDown);
    CHECK(hands.view.caret().line == 0);
    CHECK(hands.view.caret().column > 60);
    CHECK(hands.view.caret().column < 100);
    hands.press(keys::kEnd);
    CHECK(hands.view.caret().column < static_cast<int>(line.size()) - 1);
}
