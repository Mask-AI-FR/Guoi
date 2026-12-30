#include "editor/hands.hpp"

#include <doctest/doctest.h>

using guoi::test::Hands;
namespace keys = guoi::keys;

TEST_CASE("the next same word is taken too, whole words only, round the end") {
    Hands hands("cat\ncategory\ncat c¦at\n");
    hands.run("next_match");
    CHECK(hands.shows() == "cat\ncategory\ncat «cat¦\n");
    hands.run("next_match");
    CHECK(hands.shows() == "«cat¦\ncategory\ncat «cat¦\n");
    hands.run("next_match");
    CHECK(hands.shows() == "«cat¦\ncategory\n«cat¦ «cat¦\n");
    hands.run("next_match");
    CHECK(hands.document.cursors().size() == 3);
}

TEST_CASE("a part of a word is found inside words") {
    Hands hands("«ca¦t scatter");
    hands.run("next_match");
    CHECK(hands.shows() == "«ca¦t s«ca¦tter");
}

TEST_CASE("all same words at once") {
    Hands hands("a¦ b a\nab a");
    hands.run("all_matches");
    CHECK(hands.shows() == "«a¦ b «a¦\nab «a¦");
    hands.type("xy");
    CHECK(hands.text() == "xy b xy\nab xy");
}

TEST_CASE("cursors are added above and below, through short lines") {
    Hands hands("long line¦\n\nanother line");
    hands.run("cursor_down");
    hands.run("cursor_down");
    CHECK(hands.shows() == "long line¦\n¦\nanother l¦ine");
    hands.run("cursor_down");
    CHECK(hands.document.cursors().size() == 3);
    Hands top("a¦b");
    top.run("cursor_up");
    CHECK(top.shows() == "a¦b");
}

TEST_CASE("the selection grows step by step and shrinks back") {
    Hands hands("one\n  call na¦me now\nend");
    hands.run("grow");
    CHECK(hands.shows() == "one\n  call «name¦ now\nend");
    hands.run("grow");
    CHECK(hands.shows() == "one\n  «call name now¦\nend");
    hands.run("grow");
    CHECK(hands.shows() == "«one\n  call name now\nend¦");
    hands.run("shrink");
    hands.run("shrink");
    CHECK(hands.shows() == "one\n  call «name¦ now\nend");
    hands.run("shrink");
    CHECK(hands.shows() == "one\n  call na¦me now\nend");
}

TEST_CASE("the caret goes to the other bracket and back") {
    Hands hands("f¦(a, g(b), [c])", "a.txt");
    hands.run("bracket");
    CHECK(hands.shows() == "f(a, g(b), [c])¦");
    hands.run("bracket");
    CHECK(hands.shows() == "f¦(a, g(b), [c])");
    Hands none("a¦b");
    none.run("bracket");
    CHECK(none.shows() == "a¦b");
}
