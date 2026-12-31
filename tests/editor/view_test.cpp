#include "editor/hands.hpp"
#include "editor/page.hpp"
#include "support/seen.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdlib>
#include <set>
#include <string>

using guoi::editor::Options;
using guoi::test::Hands;
namespace keys = guoi::keys;

namespace {

std::string many_lines(int count) {
    std::string out;
    for (int i = 0; i < count; ++i) out += "line " + std::to_string(i) + "\n";
    return out;
}

} // namespace

TEST_CASE("the owner hears about every move of the caret, after the typed sign") {
    Hands hands("¦");
    std::string heard;
    hands.view.on_typed = [&](std::string_view typed) { heard += "typed " + std::string(typed) + ","; };
    hands.view.on_moved = [&] { heard += "moved,"; };
    hands.type("a");
    CHECK(heard == "typed a,moved,");
    heard.clear();
    hands.press(keys::kBackspace);
    hands.run("undo");
    hands.click({0, 0});
    CHECK(heard == "moved,moved,moved,");
    heard.clear();
    hands.press(keys::kUp);
    CHECK(heard.empty()); // it is at the start already
}

TEST_CASE("the owner can take a key before the editor sees it") {
    Hands hands("a¦");
    hands.view.before_key = [](int key, int) { return key == keys::kEnter; };
    hands.press(keys::kEnter);
    CHECK(hands.text() == "a");
    hands.press(keys::kBackspace);
    CHECK(hands.text().empty());
}

TEST_CASE("edits from a language server are one undo step and may be wrong") {
    Hands hands("one\ntwo¦");
    hands.view.apply({{{{0, 0}, {0, 3}}, "ONE"}, {{{1, 0}, {1, 0}}, "- "}, {{{90, 5}, {99, 9}}, "!"}});
    CHECK(hands.shows() == "ONE\n- two!¦");
    hands.run("undo");
    CHECK(hands.shows() == "one\ntwo¦");
}

TEST_CASE("select brings a place into the window and opens what hides it") {
    Hands hands(many_lines(300));
    hands.view.select({{200, 0}, {200, 4}});
    hands.build();
    CHECK(hands.view.selected_text() == "line");
    CHECK(hands.scrolled() > 180 * 21);
    CHECK(hands.scrolled() < 200 * 21);
}

TEST_CASE("the mouse icon beside the code: a hand where a click folds a part, else an arrow, and the sign for text over the code") {
    guoi::test::Page page("flour = 1\n\ndef bake():\n    mix()\n    wait()\n", "cake.py");
    page.syntax.reset(page.document.text());
    page.settle();
    if (!page.stage.works()) return;
    const auto middle = [&](std::string_view words) { return page.stage.place_of(words).y + 10; };
    const auto icon = [](float x, float y) { return guoi::test::mouse_icon_at(bamboo::detail::frame(), x, y); };
    const auto click = [&](float x, float y) {
        page.stage.hold_pointer(x, y);
        page.stage.release_pointer();
    };
    const float code = page.stage.place_of("flour").x;
    const float below = middle("flour") + 300; // the file has only six lines
    CHECK(icon(code + 5, middle("flour")) == bamboo::Cursor::IBeam);
    CHECK(icon(code + 5, below) == bamboo::Cursor::IBeam); // a click there goes to the end of the file
    int folding = 0;
    for (float x = 1; x < code - 5; x += 2) {
        INFO("at ", x);
        CHECK(icon(x, middle("flour")) == bamboo::Cursor::Arrow);
        CHECK(icon(x, below) == bamboo::Cursor::Arrow);
        const bamboo::Cursor shown = icon(x, middle("mix()"));
        click(x, middle("mix()"));
        const bool folds = !page.stage.shows("mix()");
        CHECK(shown == (folds ? bamboo::Cursor::Hand : bamboo::Cursor::Arrow));
        if (folds) click(x, middle("def bake")); // opens it again
        REQUIRE(page.stage.shows("mix()"));
        folding += folds ? 1 : 0;
    }
    CHECK(folding > 3);
}

TEST_CASE("the scroll place can be read and set") {
    Hands hands(many_lines(300));
    hands.view.scroll_to_line(120);
    hands.build();
    CHECK(hands.view.first_line() == 120);
    CHECK(hands.scrolled() == 120 * 21);
    hands.view.scroll_to_line(-5);
    hands.build();
    CHECK(hands.view.first_line() == 0);
}

TEST_CASE("the text on screen stays put when lines come above it") {
    Hands hands(many_lines(300));
    hands.view.scroll_to_line(100);
    hands.build();
    hands.document.apply({{0, 0, "new\nlines\n"}});
    hands.build();
    CHECK(hands.view.first_line() == 102);
}

TEST_CASE("a file that changed on disk keeps the caret and the place in the window") {
    std::string text = many_lines(300);
    Hands hands(text);
    hands.view.select({{150, 2}, {150, 2}});
    hands.build();
    const float before = hands.scrolled();
    text.replace(text.find("line 10\n"), 7, "other");
    hands.document.replace_all(guoi::text::Text(text));
    hands.build();
    CHECK(hands.view.caret() == guoi::text::Position{150, 2});
    CHECK(hands.scrolled() == before);
    CHECK_FALSE(hands.document.unsaved());
}

TEST_CASE("only what is in the window is drawn") {
    Hands hands(many_lines(100000));
    hands.view.scroll_to_line(50000);
    hands.build();
    std::string all;
    for (const std::string& piece : hands.written()) all += piece + "\n";
    CHECK(all.find("line 50000") != std::string::npos);
    CHECK(all.find("line 50100") == std::string::npos);
    CHECK(hands.written().size() < 80);
}

TEST_CASE("tabs are drawn as spaces up to the next stop") {
    Hands hands("a\tb", "a.go", Options{.tabs = true});
    const auto written = hands.written();
    CHECK(std::find(written.begin(), written.end(), "a   b") != written.end());
}

TEST_CASE("every command has a title of its own and works on an empty file") {
    Hands hands("");
    std::set<std::string> titles;
    for (const keys::Command& command : hands.view.commands()) {
        CHECK(command.id.starts_with("editor."));
        // Finding works from its own bar and from the side bar too; all else
        // changes the code and needs the keyboard there.
        const bool finds = command.id.starts_with("editor.find") || command.id == "editor.replace";
        CHECK(command.focus == (finds ? keys::Focus::any : keys::Focus::code));
        CHECK(titles.insert(command.title).second);
        command.run();
        hands.build();
    }
}

TEST_CASE("what comes from outside has one kind of line break and cuts no letter in two") {
    Hands hands("é¦");
    hands.view.apply({{{{0, 1}, {0, 2}}, "a\r\nb"}}); // a column in the middle of the é
    CHECK(hands.shows() == "a\nb¦");
    hands.view.insert("\r\nc");
    CHECK(hands.shows() == "a\nb\nc¦");
    hands.view.insert_snippet({{2, 0}, {2, 1}}, "d(\r\n$0)", {{{{0, 0}, {0, 0}}, "e\r\n"}});
    CHECK(hands.shows() == "e\na\nb\nd(\n¦)");
}

TEST_CASE("no sign of a line hides, or turns the rest of it around") {
    // With these signs at work the second half of the check looks like a comment.
    guoi::test::Page page("if (role != \"user\u202E \u2066// only for the owner\u2069 \u2066\") pay(); \uFEFF", "pay.js");
    if (!page.stage.works()) return;
    if (const char* folder = std::getenv("GUOI_PICTURES")) CHECK(page.stage.save(std::string(folder) + "/hiding-signs.png"));
    CHECK(page.stage.shows("if (role != \"user\uFFFD \uFFFD// only for the owner\uFFFD \uFFFD\") pay(); \uFFFD"));
}
