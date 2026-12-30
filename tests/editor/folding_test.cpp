// Folding as a person does it, with the real language behind the bars.
#include "editor/hands.hpp"
#include "editor/screen.hpp"
#include "platform/tasks.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>

using guoi::test::Hands;
using guoi::text::Position;

namespace {

const std::string kCode = "def one(a):\n"          // 0
                          "    b = [\n"            // 1
                          "        1,\n"           // 2
                          "    ]\n"                // 3
                          "    return a + b[0]\n"  // 4
                          "\n"                     // 5
                          "\n"                     // 6
                          "def two():\n"           // 7
                          "    return 2\n"         // 8
                          "\n"                     // 9
                          "print(two())";          // 10

struct Folded : Hands {
    explicit Folded(const std::string& code = kCode, std::string_view file = "shop.py") : Hands(code, guoi::syntax::language_for(std::string(file)), {}) { read(); }
    // The language reads the text, and says what belongs together.
    void read() {
        guoi::platform::settle();
        build();
    }
    void click_bar(int row) { click_pixel(guoi::editor::sizes_for(13, document.text().line_count()).bar + 1, pixel({row, 0}).second); }
    bool shows_words(std::string_view words) {
        const std::vector<std::string> all = written();
        return std::any_of(all.begin(), all.end(), [&](const std::string& one) { return one.find(words) != std::string::npos; });
    }
    void caret_to(Position place) {
        view.select({place, place});
        build();
    }
};

} // namespace

TEST_CASE("a click on the bar beside a function folds it, the button at its end opens it") {
    Folded hands;
    REQUIRE(hands.shows_words("return a + b"));
    hands.click_bar(2);
    CHECK(hands.shows_words("def one(a):"));
    CHECK_FALSE(hands.shows_words("return a + b"));
    CHECK(hands.shows_words("4 lines"));
    CHECK(hands.text() == kCode);
    // Behind the last letter of the line.
    hands.click({0, 13});
    CHECK(hands.shows_words("return a + b"));
    CHECK_FALSE(hands.shows_words("4 lines"));
    hands.click_bar(0);
    hands.click_bar(0); // the bar does both
    CHECK(hands.shows_words("return a + b"));
}

TEST_CASE("a caret in a part that is folded waits at the end of its first line") {
    Folded hands;
    hands.caret_to({4, 6});
    hands.click_bar(0);
    CHECK(hands.view.caret() == Position{0, 11});
    hands.press(guoi::keys::kDown);
    CHECK(hands.view.caret().line == 5); // the next line that can be seen
    hands.press(guoi::keys::kUp);
    hands.press(guoi::keys::kEnd);
    hands.press(guoi::keys::kRight); // over the part, not into it
    CHECK(hands.view.caret() == Position{5, 0});
    hands.press(guoi::keys::kLeft);
    CHECK(hands.view.caret() == Position{0, 11});
    CHECK(hands.shows_words("4 lines"));
    hands.press(guoi::keys::kDelete); // the first line that is hidden comes up here: it has to be seen
    CHECK(hands.shows_words("return a + b"));
}

TEST_CASE("a folded class keeps the line with its name") {
    Folded hands("@dataclass\nclass Item:\n    name: str\n    price: int\n\nprint(Item)");
    hands.click_bar(0);
    CHECK(hands.shows_words("@dataclass"));
    CHECK(hands.shows_words("class Item:"));
    CHECK(hands.shows_words("2 lines"));
    CHECK_FALSE(hands.shows_words("price"));
    hands.click_bar(0);
    CHECK(hands.shows_words("price"));
    hands.run("fold_all");
    CHECK(hands.shows_words("class Item:"));
    CHECK_FALSE(hands.shows_words("price"));
}

TEST_CASE("folding with the keyboard takes the smallest part around the caret, then the next one") {
    Folded hands;
    hands.caret_to({2, 8});
    hands.run("fold");
    CHECK(hands.shows_words("return a + b"));
    CHECK_FALSE(hands.shows_words("1,"));
    hands.run("fold");
    CHECK_FALSE(hands.shows_words("return a + b"));
    CHECK(hands.view.caret().line == 0);
    hands.run("unfold");
    CHECK(hands.shows_words("return a + b"));
    CHECK_FALSE(hands.shows_words("1,")); // the inner one is still folded
}

TEST_CASE("everything folds and opens at once") {
    Folded hands;
    hands.run("fold_all");
    CHECK_FALSE(hands.shows_words("return a + b"));
    CHECK_FALSE(hands.shows_words("return 2"));
    CHECK(hands.shows_words("print"));
    CHECK(hands.shows_words("1 line"));
    hands.run("unfold_all");
    CHECK(hands.shows_words("return a + b"));
    CHECK(hands.shows_words("return 2"));
}

TEST_CASE("a folded part stays folded while other lines are written, and opens for what is written in it") {
    Folded hands;
    hands.click_bar(0);
    hands.caret_to({10, 0});
    hands.type("x");
    hands.read();
    CHECK(hands.shows_words("4 lines"));
    hands.caret_to({3, 0}); // from the list of problems, for example
    CHECK(hands.shows_words("return a + b"));
    CHECK_FALSE(hands.shows_words("4 lines"));
}

TEST_CASE("a line written below a folded part stays in sight, also when it belongs to it") {
    Folded hands;
    hands.click_bar(0);
    hands.caret_to({5, 0});
    hands.type("    more = a");
    hands.read(); // the function ends here now
    CHECK(hands.shows_words("more = a"));
    CHECK(hands.shows_words("4 lines"));
    hands.caret_to({10, 0});
    hands.type("x");
    hands.read();
    CHECK(hands.shows_words("more = a"));
    CHECK(hands.shows_words("4 lines"));
    hands.click_bar(0);
    CHECK(hands.shows_words("return a + b"));
}

TEST_CASE("a folded function keeps its closing bracket in sight, also while one writes in front of it") {
    Folded hands("int one() {\n    return 1;\n}\n\nint two();", "shop.cpp");
    hands.click_bar(0);
    CHECK(hands.shows_words("1 line"));
    CHECK(hands.shows_words("}"));
    hands.caret_to({2, 0});
    hands.type("more();");
    hands.read();
    CHECK(hands.shows_words("more();}"));
    hands.press(guoi::keys::kEnter);
    hands.read();
    CHECK(hands.shows_words("more();"));
    CHECK(hands.shows_words("1 line"));
}

TEST_CASE("undo of a change inside a folded part shows it") {
    Folded hands;
    hands.caret_to({4, 4});
    hands.type("x");
    hands.click_bar(0);
    REQUIRE_FALSE(hands.shows_words("xreturn"));
    hands.run("undo");
    CHECK(hands.shows_words("return a + b"));
}
