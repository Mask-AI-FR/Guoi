#include "editor/hands.hpp"

#include <doctest/doctest.h>

using guoi::editor::Options;
using guoi::test::Hands;
namespace keys = guoi::keys;

TEST_CASE("letters go where the caret is, at every cursor") {
    Hands hands("one¦\ntwo¦");
    hands.type("é!");
    CHECK(hands.shows() == "oneé!¦\ntwoé!¦");
}

TEST_CASE("typing over a selection replaces it") {
    Hands hands("a «long¦ word");
    hands.type("x");
    CHECK(hands.shows() == "a x¦ word");
}

TEST_CASE("one undo takes back a typed word with the space after it") {
    Hands hands("¦");
    hands.type("one two");
    hands.run("undo");
    CHECK(hands.shows() == "one ¦");
    hands.run("undo");
    CHECK(hands.shows() == "¦");
    hands.run("redo");
    hands.run("redo");
    CHECK(hands.shows() == "one two¦");
}

TEST_CASE("moving the caret in between starts a new undo step") {
    Hands hands("¦");
    hands.type("ab");
    hands.press(keys::kLeft);
    hands.press(keys::kRight);
    hands.type("cd");
    hands.run("undo");
    CHECK(hands.text() == "ab");
}

TEST_CASE("Enter keeps the indent and goes one step deeper after an opening") {
    Hands python("def f():¦");
    python.press(keys::kEnter);
    CHECK(python.shows() == "def f():\n    ¦");
    python.type("x = 1");
    python.press(keys::kEnter);
    CHECK(python.shows() == "def f():\n    x = 1\n    ¦");

    Hands go("func f() {¦}", "a.go", Options{.tabs = true});
    go.press(keys::kEnter);
    CHECK(go.shows() == "func f() {\n\t¦\n}");
}

TEST_CASE("Enter leaves no spaces behind on an empty line") {
    Hands hands("if x:\n    ¦");
    hands.press(keys::kEnter);
    CHECK(hands.shows() == "if x:\n\n    ¦");
}

TEST_CASE("Backspace takes a letter with its accent, an indent step, or joins lines") {
    Hands accent("cafe\u0301¦");
    accent.press(keys::kBackspace);
    CHECK(accent.shows() == "caf¦");
    Hands indent("        ¦x");
    indent.press(keys::kBackspace);
    CHECK(indent.shows() == "    ¦x");
    Hands join("a\n¦b");
    join.press(keys::kBackspace);
    CHECK(join.shows() == "a¦b");
    Hands start("¦a");
    start.press(keys::kBackspace);
    CHECK(start.shows() == "¦a");
}

TEST_CASE("Ctrl+Backspace and Ctrl+Delete take a word") {
    Hands hands("one two¦ three");
    hands.press(keys::kBackspace, keys::kCtrl);
    CHECK(hands.shows() == "one ¦ three");
    hands.press(keys::kDelete, keys::kCtrl);
    CHECK(hands.shows() == "one ¦");
}

TEST_CASE("Delete works at the end of a line and at the end of the text") {
    Hands hands("a¦\nb");
    hands.press(keys::kDelete);
    CHECK(hands.shows() == "a¦b");
    hands.press(keys::kDelete, 0, 3);
    CHECK(hands.shows() == "a¦");
}

TEST_CASE("Tab goes to the next stop, or moves the selected lines") {
    Hands caret("ab¦");
    caret.press(keys::kTab);
    CHECK(caret.shows() == "ab  ¦");
    Hands lines("«a\n\nb¦\nc");
    lines.press(keys::kTab);
    CHECK(lines.text() == "    a\n\n    b\nc");
    lines.press(keys::kTab, keys::kShift);
    CHECK(lines.text() == "a\n\nb\nc");
    Hands tabs("¦a", "a.go", Options{.tabs = true});
    tabs.press(keys::kTab);
    CHECK(tabs.shows() == "\t¦a");
}

TEST_CASE("brackets and quotes close themselves and can be typed over") {
    Hands hands("f¦");
    hands.type("(\"a\")");
    CHECK(hands.shows() == "f(\"a\")¦");
    Hands empty("¦");
    empty.type("[");
    CHECK(empty.shows() == "[¦]");
    empty.press(keys::kBackspace);
    CHECK(empty.shows() == "¦");
}

TEST_CASE("brackets typed at very many cursors are never doubled") {
    for (const int lines : {200, 300}) {
        std::string empty;
        std::string wanted;
        for (int i = 0; i < lines; ++i) {
            empty += "x¦\n";
            wanted += "x([(\"a\")])\n";
        }
        Hands hands(empty);
        hands.type("([(\"a\")])");
        CHECK(hands.text() == wanted);
    }
}

TEST_CASE("a bracket is not closed before a word, and never when that is switched off") {
    Hands word("¦name");
    word.type("(");
    CHECK(word.shows() == "(¦name");
    Hands off("¦", "a.py", Options{.close_brackets = false});
    off.type("(");
    CHECK(off.shows() == "(¦");
}

TEST_CASE("an apostrophe in a word stays alone") {
    Hands hands("don¦", "a.md");
    hands.type("'t");
    CHECK(hands.shows() == "don't¦");
}

TEST_CASE("a bracket or a quote goes around what is selected") {
    Hands hands("say «this¦ and «that¦");
    hands.type("(");
    CHECK(hands.shows() == "say («this¦) and («that¦)");
    hands.type("\"");
    CHECK(hands.text() == "say (\"this\") and (\"that\")");
}

TEST_CASE("a closing bracket on a line of its own goes under its opening") {
    Hands hands("if (x) {\n    a;\n    ¦", "a.js", Options{.close_brackets = false});
    hands.type("}");
    CHECK(hands.shows() == "if (x) {\n    a;\n}¦");
}
