#include "editor/hands.hpp"

#include <bamboo/core/primary_selection.hpp>
#include <doctest/doctest.h>

using guoi::editor::Options;
using guoi::test::Hands;
namespace keys = guoi::keys;

TEST_CASE("a click puts the caret there, also behind the end of a line and below the text") {
    Hands hands("one two\nthree");
    hands.click({0, 3});
    CHECK(hands.shows() == "one¦ two\nthree");
    hands.click({1, 40});
    CHECK(hands.shows() == "one two\nthree¦");
    hands.click({9, 2});
    CHECK(hands.view.caret().line == 1);
}

TEST_CASE("two clicks take the word, three the line") {
    Hands hands("one two_2 three\nnext");
    hands.click({0, 5}, 0, 2);
    CHECK(hands.shows() == "one «two_2¦ three\nnext");
    hands.click({0, 5});
    CHECK(hands.shows() == "«one two_2 three\n¦next");
}

TEST_CASE("dragging selects by letters, or by words after a double click") {
    Hands letters("one two three");
    letters.hold({0, 1});
    letters.drag({0, 5});
    letters.let_go();
    CHECK(letters.shows() == "o«ne t¦wo three");
    letters.drag({0, 9}); // the button is up: nothing happens
    CHECK(letters.shows() == "o«ne t¦wo three");
    Hands words("one two three");
    words.click({0, 5});
    words.hold({0, 5});
    words.drag({0, 10});
    CHECK(words.shows() == "one «two three¦");
    words.drag({0, 1});
    CHECK(words.shows() == "¦one two» three");
}

TEST_CASE("Shift+click selects from the caret, Alt+click adds a caret and takes it away") {
    Hands hands("one two\nthree¦");
    hands.click({0, 4}, keys::kShift);
    CHECK(hands.shows() == "one ¦two\nthree»");
    hands.click({0, 0});
    hands.click({1, 2}, keys::kAlt);
    CHECK(hands.shows() == "¦one two\nth¦ree");
    hands.click({0, 0}, keys::kAlt);
    CHECK(hands.shows() == "one two\nth¦ree");
}

TEST_CASE("a click or a drag on the numbers selects whole lines") {
    Hands hands("one\ntwo\nthree");
    hands.click_pixel(10, 4 + 21 * 1.5f);
    CHECK(hands.shows() == "one\n«two\n¦three");
}

TEST_CASE("Ctrl+click asks to follow the name and leaves the caret") {
    Hands hands("¦call(name)");
    guoi::text::Position followed{-1, -1};
    hands.view.on_follow = [&](guoi::text::Position place) { followed = place; };
    hands.click({0, 7}, keys::kCtrl);
    CHECK(followed.column == 7);
    CHECK(hands.shows() == "¦call(name)");
}

TEST_CASE("a right click moves the caret there, but keeps a selection it hits") {
    Hands hands("one «two¦ three");
    int menus = 0;
    hands.view.on_menu = [&](float, float) { ++menus; };
    hands.right_click({0, 5});
    CHECK(hands.shows() == "one «two¦ three");
    hands.right_click({0, 10});
    CHECK(hands.shows() == "one two th¦ree");
    CHECK(menus == 2);
}

TEST_CASE("the middle button pastes what the mouse selected last, where it points") {
    bamboo::set_primary_selection("");
    Hands hands("one two\nthre¦e\n");
    hands.ui.clipboard = "copied before";
    hands.middle_click({0, 0});
    CHECK(hands.shows() == "one two\nthre¦e\n"); // nothing was selected yet
    hands.click({0, 5}, 0, 2);
    hands.middle_click({1, 5});
    CHECK(hands.shows() == "one two\nthreetwo¦\n");
    CHECK(hands.ui.clipboard == "copied before");
    hands.run("undo");
    CHECK(hands.text() == "one two\nthree\n");
    hands.click({1, 1}); // one click selects nothing, so nothing is forgotten either
    hands.middle_click({1, 0});
    CHECK(hands.text() == "one two\ntwothree\n");
    hands.middle_click({0, -3}); // the line numbers are no place for words
    CHECK(hands.text() == "one two\ntwothree\n");
}

TEST_CASE("the middle button takes words of another program, and what was dragged over goes there") {
    bamboo::set_primary_selection("a\r\nb");
    Hands hands("one two\nthree");
    hands.middle_click({0, 0});
    CHECK(hands.shows() == "a\nb¦one two\nthree");
    hands.press(keys::kEnd, keys::kShift);
    CHECK(bamboo::primary_selection() == "a\r\nb"); // only the mouse offers what it selects
    hands.hold({1, 1});
    hands.drag({2, 2});
    hands.let_go();
    CHECK(bamboo::primary_selection() == "one two\nth");
}

TEST_CASE("the wheel with Ctrl asks for bigger letters, alone it is for the window") {
    Hands hands("one");
    int zoom = 0;
    hands.view.on_zoom = [&](int steps) { zoom += steps; };
    CHECK(hands.wheel(0, 1, keys::kCtrl));
    CHECK(zoom == 1);
    CHECK_FALSE(hands.wheel(0, -1));
}

TEST_CASE("a long line can be scrolled to the side and stays where the caret is") {
    Hands hands(std::string(400, 'x') + "end\nshort");
    hands.press(keys::kEnd);
    hands.build();
    CHECK(hands.wheel(1, 0));
    hands.press(keys::kHome);
    hands.build();
    hands.click({0, 2});
    CHECK(hands.view.caret().column == 2);
}
