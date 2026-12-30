#include "editor/page.hpp"
#include "look/tokens.hpp"

#include <doctest/doctest.h>

#include <string>

using guoi::test::Page;
namespace keys = guoi::keys;
namespace look = guoi::look;

namespace {

constexpr const char* kPrices = "price one\nPRICE two\nprices three\nno\nprice four\n";

} // namespace

#define NEEDS_A_SCREEN(page) if (!(page).stage.works()) return

TEST_CASE("words typed in the find bar are marked everywhere, and the first place after the caret is shown") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.view.select({{1, 6}, {1, 6}});
    page.stage.press('F', keys::kCtrl);
    CHECK(page.stage.keyboard() == "page/find");
    page.stage.type("price");
    CHECK(page.stage.shows("3 of 4"));
    CHECK(page.shows() == "price one\nPRICE two\n«price»s three\nno\nprice four\n");
    CHECK(Page::boxes(look::tokens().found) == 3);
    CHECK(Page::boxes(look::tokens().found_now) == 1);
    CHECK(Page::boxes(look::tokens().select) == 0);
}

TEST_CASE("Enter goes to the next place and Shift+Enter back, around the end of the text") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.type("price");
    CHECK(page.stage.shows("1 of 4"));
    page.stage.press(keys::kEnter);
    CHECK(page.stage.shows("2 of 4"));
    page.stage.press(keys::kEnter, keys::kShift);
    page.stage.press(keys::kEnter, keys::kShift);
    CHECK(page.stage.shows("4 of 4"));
    page.stage.press(keys::kEnter);
    CHECK(page.stage.shows("1 of 4"));
    CHECK(page.stage.keyboard() == "page/find");
}

TEST_CASE("after a click somewhere else the search goes on from there") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.type("pric");
    CHECK(page.stage.shows("1 of 4"));
    page.view.select({{3, 0}, {3, 0}});
    page.stage.draw();
    CHECK(page.stage.shows("4 found"));
    page.stage.type("e");
    CHECK(page.stage.shows("4 of 4"));
}

TEST_CASE("longer words do not jump ahead while they are typed") {
    Page page("p\npr\npri\nprice\n");
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.type("p");
    CHECK(page.shows().starts_with("«p»\n"));
    page.stage.type("r");
    CHECK(page.shows().starts_with("p\n«pr»\n"));
    page.stage.press(keys::kBackspace);
    CHECK(page.shows().starts_with("«p»\n"));
}

TEST_CASE("words that are nowhere: the bar says so, and the caret is back where it was") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.view.select({{3, 1}, {3, 1}});
    page.stage.press('F', keys::kCtrl);
    page.stage.type("four");
    CHECK(page.stage.shows("1 of 1"));
    page.stage.type("x");
    CHECK(page.stage.shows("Not found"));
    CHECK(page.view.selection() == guoi::text::Range{{3, 1}, {3, 1}});
}

TEST_CASE("selected words are looked for at once") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.view.select({{4, 0}, {4, 5}});
    page.stage.press('F', keys::kCtrl);
    CHECK(page.stage.shows("4 of 4"));
    // All of it is selected in the bar: typing starts again.
    page.stage.type("no");
    CHECK(page.stage.shows("1 of 1"));
}

TEST_CASE("how words are compared can be changed with the keyboard and with a click") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.type("price");
    page.stage.press('C', keys::kAlt);
    CHECK(page.stage.shows("1 of 3"));
    page.stage.press('W', keys::kAlt);
    CHECK(page.stage.shows("1 of 2"));
    page.stage.press('C', keys::kAlt);
    CHECK(page.stage.shows("1 of 3"));
    CHECK(page.stage.keyboard() == "page/find");
}

TEST_CASE("a pattern is used as one, and a wrong one says what is wrong") {
    Page page("a1 b22 c333\n");
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.press('R', keys::kAlt);
    page.stage.type("[0-9]");
    page.settle();
    CHECK(page.stage.shows("1 of 6"));
    page.stage.type("+");
    page.settle();
    CHECK(page.stage.shows("1 of 3"));
    page.stage.type("(");
    page.settle();
    CHECK(page.stage.shows("This pattern does not work: missing closing parenthesis"));
    CHECK_FALSE(page.stage.shows("Not found"));
}

TEST_CASE("Escape closes the bar: the keyboard is in the code, at the place that was found") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.type("two");
    page.stage.press(keys::kEscape);
    CHECK_FALSE(page.stage.shows("1 of 1"));
    CHECK(page.view.focused());
    CHECK(Page::boxes(look::tokens().found_now) == 0);
    page.stage.type("2");
    CHECK(page.text() == "price one\nPRICE 2\nprices three\nno\nprice four\n");
    // From the code too.
    page.stage.press('F', keys::kCtrl);
    page.view.focus();
    page.stage.draw();
    page.stage.press(keys::kEscape);
    CHECK_FALSE(page.stage.shows("Not found"));
}

TEST_CASE("F3 goes on without the bar, with the last words or the word at the caret") {
    Page page("one two\none three\none\n");
    NEEDS_A_SCREEN(page);
    page.stage.press(keys::kF1 + 2);
    CHECK(page.shows() == "one two\n«one» three\none\n");
    page.stage.press(keys::kF1 + 2);
    CHECK(page.shows() == "one two\none three\n«one»\n");
    page.stage.press(keys::kF1 + 2, keys::kShift);
    CHECK(page.shows() == "one two\n«one» three\none\n");
}

TEST_CASE("the places follow what is typed in the code") {
    Page page("one two one\n");
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.type("one");
    CHECK(page.stage.shows("1 of 2"));
    page.view.select({{0, 4}, {0, 4}});
    page.view.focus();
    page.stage.draw();
    page.stage.type("one ");
    CHECK(page.stage.shows("3 found"));
    page.stage.press('Z', keys::kCtrl);
    CHECK(page.stage.shows("2 found"));
}

TEST_CASE("replacing one place goes on to the next") {
    Page page("cat dog cat dog cat\n");
    NEEDS_A_SCREEN(page);
    page.stage.press('H', keys::kCtrl);
    CHECK(page.stage.keyboard() == "page/find");
    page.stage.type("cat");
    page.stage.press(keys::kTab);
    CHECK(page.stage.keyboard() == "page/replace");
    page.stage.type("big cat");
    page.stage.press(keys::kEnter);
    CHECK(page.shows() == "big cat dog «cat» dog cat\n");
    CHECK(page.stage.click("Replace"));
    CHECK(page.shows() == "big cat dog big cat dog «cat»\n");
    // The last one: on to the first, which is a new one by now.
    page.stage.press(keys::kEnter);
    CHECK(page.shows() == "big «cat» dog big cat dog big cat\n");
    page.stage.press('Z', keys::kCtrl); // the keyboard is in the bar: nothing happens to the code
    CHECK(page.text() == "big cat dog big cat dog big cat\n");
}

TEST_CASE("replacing everything is one undo step and says how many") {
    Page page("cat dog cat dog cat\n");
    NEEDS_A_SCREEN(page);
    page.stage.press('H', keys::kCtrl);
    page.stage.type("cat");
    page.stage.press(keys::kTab);
    page.stage.type("bird");
    CHECK(page.stage.click("Replace all"));
    CHECK(page.text() == "bird dog bird dog bird\n");
    CHECK(page.stage.shows("3 replaced"));
    page.run("undo");
    CHECK(page.text() == "cat dog cat dog cat\n");
    page.stage.press(keys::kEnter, keys::kCtrl);
    CHECK(page.text() == "bird dog bird dog bird\n");
}

TEST_CASE("a replacement can use what the brackets of a pattern caught") {
    Page page("width=3\nheight=40\n");
    NEEDS_A_SCREEN(page);
    page.stage.press('H', keys::kCtrl);
    page.stage.press('R', keys::kAlt);
    page.stage.type("([a-z]+)=([0-9]+)");
    page.settle();
    page.stage.press(keys::kTab);
    page.stage.type("$2 $1");
    page.stage.press(keys::kEnter);
    page.settle();
    CHECK(page.shows() == "3 width\n«height=40»\n");
    page.stage.press(keys::kEnter, keys::kCtrl);
    page.settle();
    CHECK(page.text() == "3 width\n40 height\n");
}

TEST_CASE("signs stay signs when the words are no pattern") {
    Page page("cost $1\n");
    NEEDS_A_SCREEN(page);
    page.stage.press('H', keys::kCtrl);
    page.stage.type("$1");
    page.stage.press(keys::kTab);
    page.stage.type("$0\\n");
    page.stage.press(keys::kEnter);
    CHECK(page.text() == "cost $0\\n\n");
}

TEST_CASE("something can be put at the start of every line, one by one") {
    Page page("a\nb\nc\n");
    NEEDS_A_SCREEN(page);
    page.stage.press('H', keys::kCtrl);
    page.stage.press('R', keys::kAlt);
    page.stage.type("^");
    page.settle();
    page.stage.press(keys::kTab);
    page.stage.type("- ");
    page.stage.press(keys::kEnter);
    page.settle();
    page.stage.press(keys::kEnter);
    page.settle();
    CHECK(page.text() == "- a\n- b\nc\n");
}

TEST_CASE("a big text is searched on another thread, and the last words win") {
    std::string text;
    for (int i = 0; i < 40000; ++i) text += "line number " + std::to_string(i) + "\n";
    Page page(text);
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.type("39999");
    page.settle();
    CHECK(page.stage.shows("1 of 1"));
    CHECK(page.view.caret() == guoi::text::Position{39999, 17});
    page.stage.press('A', keys::kCtrl);
    page.stage.type("line");
    page.settle();
    CHECK(page.stage.shows("40,000"));
}

TEST_CASE("Escape on a button of the bar closes it too") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.stage.press('F', keys::kCtrl);
    page.stage.type("price");
    page.stage.press(keys::kTab);
    REQUIRE(page.stage.keyboard().starts_with("look/icon/"));
    page.stage.press(keys::kEscape);
    CHECK_FALSE(page.stage.shows("1 of 4"));
    CHECK(page.view.focused());
}

TEST_CASE("in a narrow window the ways to look go below the words, and nothing is cut off") {
    Page page(kPrices);
    NEEDS_A_SCREEN(page);
    page.stage.resize(380, 600);
    page.stage.press('H', keys::kCtrl);
    page.stage.type("price");
    CHECK(page.shows() == "«price» one\nPRICE two\nprices three\nno\nprice four\n");
    const bamboo::Rect count = page.stage.place_of("1 of 4");
    const bamboo::Rect last = page.stage.place_of("Replace all");
    CHECK(count.y > 44); // the second line
    CHECK(count.x + count.w < 380 - 14);
    CHECK(last.y > count.y);
    CHECK(last.x + last.w < 380 - 14);
    CHECK(page.stage.place_of("price one").y > last.y + last.h); // the first line of the code stays free
}

TEST_CASE("the bar covers no place that was found, not even in the first line") {
    std::string text = "first\n";
    for (int i = 0; i < 100; ++i) text += "line\n";
    Page page(text);
    NEEDS_A_SCREEN(page);
    const float before = page.stage.place_of("first").y;
    page.stage.press('F', keys::kCtrl);
    CHECK(page.stage.place_of("first").y == before); // nothing jumps
    page.stage.type("firs");
    CHECK(page.stage.place_of("first").y >= 44);
    page.stage.press(keys::kEscape);
    CHECK(page.stage.place_of("first").y == before);
}
