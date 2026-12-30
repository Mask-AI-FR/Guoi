// The row of tabs in the whole window: the one that is shown can always be read.
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using namespace guoi;

namespace {

constexpr float kPad = 8; // free at both ends of the row

// The whole tab whose name begins like this: icon, name, dot of unsaved words.
bamboo::Rect tab_with(std::string_view beginning) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (const test::SeenText& text : test::seen_texts(frame)) {
        if (!text.words.starts_with(beginning)) continue;
        for (bamboo::NodeId id = text.id; id != bamboo::kInvalidNode; id = frame.node(id).parent) {
            if (std::string_view(frame.node(id).key).starts_with("tab-")) return frame.node(id).rect;
        }
    }
    FAIL("no tab begins with " << std::string(beginning));
    return {};
}

} // namespace

TEST_CASE("the tab that is shown stays on the screen when it grows and when the window shrinks") {
    constexpr int kTabs = 6; // there is room for three
    test::WholeWindow::Files files;
    for (int i = 0; i < kTabs; ++i) files.push_back({std::to_string(10 + i) + "_the_whole_book_of_recipes_and_prices_of_the_bakery.txt", "words"});
    test::WholeWindow window(files);
    if (!window.works()) return;
    for (int i = 0; i < kTabs; ++i) {
        window.press('K', keys::kCtrl);
        window.type(std::to_string(10 + i));
        window.press(keys::kEnter);
    }
    const std::string last = std::to_string(10 + kTabs - 1);
    const float before = tab_with(last).w;

    window.type("more "); // now it carries a dot
    const bamboo::Rect typed = tab_with(last);
    CHECK(typed.w > before);
    CHECK(typed.x >= window::kSideWidth);
    CHECK(typed.x + typed.w <= 1280 - kPad);

    window.stage().resize(900, 800);
    window.settle();
    const bamboo::Rect narrow = tab_with(last);
    CHECK(narrow.x >= window::kSideWidth);
    CHECK(narrow.x + narrow.w <= 900 - kPad);

    // Less room than one tab needs: its name can be read from the start.
    window.stage().resize(480, 800);
    window.settle();
    const bamboo::Rect wide = tab_with(last);
    CHECK(wide.w > 480 - 180);
    CHECK(wide.x >= 180);
}
