#include "editor/hands.hpp"

#include <doctest/doctest.h>

using guoi::editor::Options;
using guoi::test::Hands;
namespace keys = guoi::keys;

TEST_CASE("comments go on and off, under each other") {
    Hands hands("«if a:\n    b\n\n    c¦");
    hands.run("comment");
    CHECK(hands.text() == "# if a:\n#     b\n\n#     c");
    hands.run("comment");
    CHECK(hands.text() == "if a:\n    b\n\n    c");
}

TEST_CASE("a language without line comments gets the other kind") {
    Hands hands("<p>¦</p>", "a.html");
    hands.run("comment");
    CHECK(hands.text() == "<!-- <p></p> -->");
    hands.run("comment");
    CHECK(hands.text() == "<p></p>");
}

TEST_CASE("lines move up and down with their selection, and stop at the ends") {
    Hands hands("a\n«b\nc¦\nd");
    hands.run("move_up");
    CHECK(hands.shows() == "«b\nc¦\na\nd");
    hands.run("move_up");
    CHECK(hands.shows() == "«b\nc¦\na\nd");
    hands.run("move_down");
    hands.run("move_down");
    CHECK(hands.shows() == "a\nd\n«b\nc¦");
    hands.run("move_down");
    CHECK(hands.shows() == "a\nd\n«b\nc¦");
}

TEST_CASE("lines are copied up and down") {
    Hands down("a¦b\nc");
    down.run("copy_down");
    CHECK(down.shows() == "ab\na¦b\nc");
    Hands up("a¦b\nc");
    up.run("copy_up");
    CHECK(up.shows() == "a¦b\nab\nc");
}

TEST_CASE("deleting a line leaves no hole, also at the end") {
    Hands middle("a\nb¦b\nc");
    middle.run("delete_line");
    CHECK(middle.text() == "a\nc");
    CHECK(middle.view.caret().line == 1);
    Hands last("a\nb¦");
    last.run("delete_line");
    CHECK(last.text() == "a");
}

TEST_CASE("joining lines puts one space between them") {
    Hands hands("a =¦\n    1");
    hands.run("join_lines");
    CHECK(hands.text() == "a = 1");
}

TEST_CASE("a new line opens below and above without cutting this one") {
    Hands below("    on¦e\ntwo");
    below.run("line_below");
    CHECK(below.shows() == "    one\n    ¦\ntwo");
    Hands above("    on¦e");
    above.run("line_above");
    CHECK(above.shows() == "    ¦\n    one");
}

TEST_CASE("selecting a line again takes the next one too") {
    Hands hands("a\nb¦b\nc\nd");
    hands.run("select_line");
    CHECK(hands.shows() == "a\n«bb\n¦c\nd");
    hands.run("select_line");
    CHECK(hands.shows() == "a\n«bb\nc\n¦d");
}

TEST_CASE("lines are sorted, letters change size") {
    Hands sorted("«pear\napple\nfig¦");
    sorted.run("sort_lines");
    CHECK(sorted.text() == "apple\nfig\npear");
    Hands upper("one é¦té");
    upper.run("upper");
    CHECK(upper.text() == "one ÉTÉ");
    upper.run("lower");
    CHECK(upper.text() == "one été");
}

TEST_CASE("one undo takes back a command at many cursors") {
    Hands hands("a¦\nb¦\nc¦");
    hands.run("comment");
    CHECK(hands.text() == "# a\n# b\n# c");
    hands.run("undo");
    CHECK(hands.shows() == "a¦\nb¦\nc¦");
}

TEST_CASE("copy and paste keep one piece for each cursor") {
    Hands hands("«one¦ «two¦\n");
    hands.run("copy");
    CHECK(hands.ui.clipboard == "one\ntwo");
    hands.press(keys::kRight);
    hands.type(",");
    hands.run("paste");
    CHECK(hands.text() == "one,one two,two\n");
}

TEST_CASE("without a selection the whole line is copied and pasted above") {
    Hands hands("one\nt¦wo\nthree");
    hands.run("copy");
    CHECK(hands.ui.clipboard == "two\n");
    hands.run("paste");
    CHECK(hands.shows() == "one\ntwo\nt¦wo\nthree");
    hands.run("cut");
    CHECK(hands.text() == "one\ntwo\nthree");
}

TEST_CASE("text from outside is made safe before it goes in") {
    Hands hands("¦");
    hands.ui.clipboard = "a\r\nb\rc\xff";
    hands.run("paste");
    CHECK(hands.text() == "a\nb\nc\uFFFD");
}

TEST_CASE("pasted code takes the indent of the place it goes to") {
    Hands hands("def f():\n    ¦");
    hands.ui.clipboard = "if a:\n    b()\nc()";
    hands.run("paste");
    CHECK(hands.text() == "def f():\n    if a:\n        b()\n    c()");
}
