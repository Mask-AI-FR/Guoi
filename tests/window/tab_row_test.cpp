// The row of tabs in the whole window: the one that is shown can always be read.
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using namespace guoi;

namespace {

constexpr float kPad = 8; // free at both ends of the row
constexpr int kTabs = 6;  // there is room for three

test::WholeWindow::Files long_names() {
    test::WholeWindow::Files files;
    for (int i = 0; i < kTabs; ++i) files.push_back({std::to_string(10 + i) + "_the_whole_book_of_recipes_and_prices_of_the_bakery.txt", "words"});
    return files;
}

void open(test::WholeWindow& window, std::string_view typed) {
    window.press('K', keys::kCtrl);
    window.type(typed);
    window.press(keys::kEnter);
}

// The last one is shown then.
void open_all(test::WholeWindow& window) {
    for (int i = 0; i < kTabs; ++i) open(window, std::to_string(10 + i));
}

// The whole tab whose name begins like this: icon, name, dot of unsaved words.
// Nothing when its name is out of sight.
bamboo::Rect tab_with(std::string_view beginning) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (const test::SeenText& text : test::seen_texts(frame)) {
        if (!text.words.starts_with(beginning)) continue;
        for (bamboo::NodeId id = text.id; id != bamboo::kInvalidNode; id = frame.node(id).parent) {
            if (std::string_view(frame.node(id).key).starts_with("tab-")) return frame.node(id).rect;
        }
    }
    return {};
}

bool sees_the_last(float left, float right) {
    const bamboo::Rect tab = tab_with(std::to_string(10 + kTabs - 1));
    return tab.w > 0 && tab.x >= left && tab.x + tab.w <= right - kPad;
}

constexpr float kInTheRow = 68; // so far down is its middle

// The words in the row of tabs, not those of the tree beside it.
const bamboo::Node* in_the_row(std::string_view words) {
    constexpr float kRowEnds = 90;
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (const test::SeenText& text : test::seen_texts(frame)) {
        const bamboo::Node& node = frame.node(text.id);
        if (text.words == words && node.rect.x > window::kSideWidth && node.rect.y < kRowEnds) return &node;
    }
    return nullptr;
}

float place_in_the_row(std::string_view words) {
    const bamboo::Node* node = in_the_row(words);
    return node ? node->rect.x : 0;
}

bool has_a_colour_of_its_own(std::string_view words) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    const bamboo::Node* node = in_the_row(words);
    while (node && !node->key.starts_with("tab-")) node = node->parent == bamboo::kInvalidNode ? nullptr : &frame.node(node->parent);
    return node && node->style.bg.visible();
}

} // namespace

TEST_CASE("the tab that is shown stays on the screen when it grows and when the window shrinks") {
    test::WholeWindow window(long_names());
    if (!window.works()) return;
    open_all(window);
    const std::string last = std::to_string(10 + kTabs - 1);
    const float before = tab_with(last).w;

    window.type("more "); // now it carries a dot
    CHECK(tab_with(last).w > before);
    CHECK(sees_the_last(window::kSideWidth, 1280));

    window.stage().resize(900, 800);
    window.settle();
    CHECK(sees_the_last(window::kSideWidth, 900));

    // Less room than one tab needs: its name can be read from the start.
    window.stage().resize(480, 800);
    window.settle();
    const bamboo::Rect wide = tab_with(last);
    CHECK(wide.w > 480 - 180);
    CHECK(wide.x >= 180);
}

TEST_CASE("the tab that is shown stays on the screen when the side bar comes back") {
    test::WholeWindow window(long_names());
    if (!window.works()) return;
    open_all(window);
    window.press('B', keys::kCtrl);
    CHECK(sees_the_last(0, 1280));
    window.press('B', keys::kCtrl);
    CHECK(sees_the_last(window::kSideWidth, 1280));
}

TEST_CASE("the wheel over the tabs may take the one that is shown out of sight") {
    test::WholeWindow window(long_names());
    if (!window.works()) return;
    open_all(window);
    window.type("more ");
    REQUIRE(sees_the_last(window::kSideWidth, 1280));
    // One notch after the other, as a hand does it. The first may only bring the row
    // back to its end: the hidden screen keeps the place it had in the case before.
    for (int notch = 0; notch < 5; ++notch) REQUIRE(window.stage().wheel(900, kInTheRow, 1));
    CHECK_FALSE(sees_the_last(window::kSideWidth, 1280));
    window.stage().hover(700, 400);
    window.settle();
    CHECK_FALSE(sees_the_last(window::kSideWidth, 1280));
}

TEST_CASE("the cross takes a short name of a folder away as a whole, and a long one only at its end") {
    test::WholeWindow window({{"old/orders.py", "a = 1\n"}, {"components/orders.py", "a = 2\n"}});
    if (!window.works()) return;
    open(window, "old/orders");
    open(window, "components/orders");
    const float old = place_in_the_row("old");
    const float components = place_in_the_row("components");
    REQUIRE(old > 0);
    REQUIRE(components > 0);
    window.stage().hover(old + 4, kInTheRow);
    CHECK(place_in_the_row("old") == 0);
    window.stage().hover(components + 4, kInTheRow);
    CHECK(place_in_the_row("components") == components);
    CHECK(place_in_the_row("old") == old);
}

TEST_CASE("a tab keeps its colour while its menu is open") {
    test::WholeWindow window({{"first.txt", "one\n"}, {"second.txt", "two\n"}});
    if (!window.works()) return;
    open(window, "first");
    open(window, "second");
    REQUIRE_FALSE(has_a_colour_of_its_own("first.txt"));
    window.stage().right_click(place_in_the_row("first.txt") + 4, kInTheRow);
    REQUIRE(window.shows("Close the others"));
    CHECK(has_a_colour_of_its_own("first.txt"));
}
