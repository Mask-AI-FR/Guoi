#include "editor/hands.hpp"
#include "editor/snippet.hpp"

#include <doctest/doctest.h>

using guoi::editor::Options;
using guoi::editor::read_snippet;
using guoi::editor::Snippet;
using guoi::test::Hands;
namespace keys = guoi::keys;

TEST_CASE("a snippet is read with its places, also when it is written wrong") {
    const Snippet full = read_snippet("for ${1:x} in $2:\n\t$1.$0", "  ", "    ");
    CHECK(full.text == "for x in :\n      x.");
    REQUIRE(full.places.size() == 4);
    CHECK(full.places[0].number == 1);
    CHECK(full.places[0].from == 4);
    CHECK(full.places[0].to == 5);
    CHECK(full.places[2].from == 17);
    CHECK(read_snippet(R"(\$1 costs \\ ${1:a\}b})", "", "").text == "$1 costs \\ a}b");
    CHECK(read_snippet("${1:never closed", "", "").text == "${1:never closed");
    CHECK(read_snippet("$name ${x} $", "", "").text == "$name ${x} $");
    CHECK(read_snippet("plain", "", "").places.empty());
}

TEST_CASE("Tab visits the places of a snippet and ends at the last one") {
    Hands hands("fo¦");
    hands.view.insert_snippet({{0, 0}, {0, 2}}, "for ${1:x} in ${2:list}:\n\t$0");
    hands.build();
    CHECK(hands.shows() == "for «x¦ in list:\n    ");
    hands.type("item");
    hands.press(keys::kTab);
    CHECK(hands.shows() == "for item in «list¦:\n    ");
    hands.press(keys::kTab, keys::kShift);
    CHECK(hands.shows() == "for «item¦ in list:\n    ");
    hands.press(keys::kTab, 0, 2);
    CHECK(hands.shows() == "for item in list:\n    ¦");
    hands.press(keys::kTab); // the visit is over: a Tab is a Tab again
    CHECK(hands.shows() == "for item in list:\n        ¦");
}

TEST_CASE("all copies of a place change together") {
    Hands hands("¦");
    hands.view.insert_snippet({}, "<$1>$2</$1>");
    hands.build();
    hands.type("b");
    CHECK(hands.shows() == "<b¦></b¦>");
    hands.press(keys::kTab);
    CHECK(hands.shows() == "<b>¦</b>");
}

TEST_CASE("places that touch each other stay apart") {
    Hands hands("¦");
    hands.view.insert_snippet({}, "$1$2!");
    hands.build();
    hands.type("ab");
    hands.press(keys::kTab);
    hands.type("cd");
    CHECK(hands.shows() == "abcd¦!");
    hands.press(keys::kTab, keys::kShift);
    CHECK(hands.shows() == "«ab¦cd!");
}

TEST_CASE("Escape or a click elsewhere ends the visit") {
    Hands escape("¦");
    escape.view.insert_snippet({}, "f($1, $2)");
    escape.build();
    escape.press(keys::kEscape);
    escape.press(keys::kTab);
    CHECK(escape.shows() == "f(  ¦, )");
    Hands click("¦");
    click.view.insert_snippet({}, "f($1, $2)");
    click.build();
    click.click({0, 0});
    click.press(keys::kTab);
    CHECK(click.shows() == "    ¦f(, )");
}

TEST_CASE("one undo takes a snippet back with its other edits") {
    Hands hands("use\n  so¦");
    hands.view.insert_snippet({{1, 2}, {1, 4}}, "sort($1)", {{{{0, 0}, {0, 0}}, "import sort\n"}});
    hands.build();
    CHECK(hands.shows() == "import sort\nuse\n  sort(¦)");
    hands.type("x");
    CHECK(hands.shows() == "import sort\nuse\n  sort(x¦)");
    hands.run("undo");
    hands.run("undo");
    CHECK(hands.shows() == "use\n  so¦");
    hands.press(keys::kTab);
    CHECK(hands.text() == "use\n  so    ");
}

TEST_CASE("a suggestion goes in at every cursor where the same was typed") {
    Hands hands("pr¦\n  pr¦\nxy¦\npr¦");
    hands.view.insert_snippet({{3, 0}, {3, 2}}, "print($1)\n\tnext");
    hands.build();
    CHECK(hands.shows() == "print(¦)\n    next\n  print(¦)\n      next\nxyprint(¦)\n    next\nprint(¦)\n    next");
}

TEST_CASE("a suggestion inside a place of a snippet leaves the snippet going") {
    Hands hands("¦");
    hands.view.insert_snippet({}, "f($1, $2)");
    hands.build();
    hands.type("na");
    hands.view.insert_snippet({{0, 2}, {0, 4}}, "name");
    hands.build();
    hands.press(keys::kTab);
    CHECK(hands.shows() == "f(name, ¦)");
}

TEST_CASE("the closing bracket of a suggestion can be typed over") {
    Hands hands("pri¦");
    hands.view.insert_snippet({{0, 0}, {0, 3}}, "price(${1:count}, ${2:tax})");
    hands.build();
    hands.type("1");
    hands.press(keys::kTab);
    hands.type("2);");
    CHECK(hands.shows() == "price(1, 2);¦");
    hands.run("select_all");
    hands.view.insert_snippet({{0, 0}, {0, 12}}, "add(list[\"$0\"])");
    hands.build();
    hands.type("a\"])");
    CHECK(hands.shows() == "add(list[\"a\"])¦");
    hands.type(")"); // this one is new
    CHECK(hands.shows() == "add(list[\"a\"]))¦");
}

TEST_CASE("a bracket behind a suggestion belongs to the text, not to the suggestion") {
    Hands hands("f(¦)", "a.py", Options{.close_brackets = false});
    hands.view.insert_snippet({{0, 2}, {0, 2}}, "g($1)");
    hands.build();
    hands.type("x))");
    CHECK(hands.shows() == "f(g(x))¦)");
}

TEST_CASE("the owner hears that the caret moved after a snippet") {
    Hands hands("¦");
    int moves = 0;
    hands.view.on_moved = [&] { ++moves; };
    hands.view.insert_snippet({}, "a($1)");
    CHECK(moves == 1);
}

TEST_CASE("a wrong range from outside does no harm") {
    Hands hands("ab¦");
    hands.view.insert_snippet({{9, 9}, {0, 1}}, "$1x", {{{{-3, -3}, {7, 7}}, "all"}});
    hands.build();
    CHECK(hands.text() == "ax");
}
