// The row of tabs above the terminals, without a shell behind them: the one that
// is shown can always be read.
#include "terminal/tab_row.hpp"

#include "look/widgets.hpp"
#include "support/seen.hpp"
#include "support/stage.hpp"

#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <vector>

using namespace guoi;

namespace {

// The whole tab of this terminal lies in the part of the row that is on the screen.
bool seen_whole(int id) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    const bamboo::NodeId tab = test::element_named(frame, "terminal-tab-" + std::to_string(id));
    if (tab == bamboo::kInvalidNode) return false;
    const bamboo::Rect box = frame.node(tab).rect;
    bamboo::NodeId row = frame.node(tab).parent;
    while (row != bamboo::kInvalidNode && !frame.node(row).style.scroll.enabled) row = frame.node(row).parent;
    if (row == bamboo::kInvalidNode) return false;
    const bamboo::Rect room = frame.node(row).rect;
    return box.x >= room.x && box.x + box.w <= room.x + room.w;
}

} // namespace

TEST_CASE("the terminal that is shown keeps its tab on the screen when its name grows and when the window shrinks") {
    constexpr int kTerminals = 14;
    look::close_overlays(); // of a test before this one
    std::vector<terminal::TabView> tabs;
    for (int i = 1; i <= kTerminals; ++i) tabs.push_back({.id = i, .name = "bakery " + std::to_string(i)});
    const auto row = std::make_shared<terminal::TabRow>(terminal::TabRow::Hooks{});
    test::Stage stage([&](bamboo::Ui& ui) {
        return bamboo::div().flex_col().size_full().child(row->build(ui, tabs, kTerminals)).child(look::overlays(ui));
    });
    if (!stage.works()) return;
    stage.draw();
    CHECK(seen_whole(kTerminals));
    CHECK_FALSE(seen_whole(1)); // there are more than the row has room for

    tabs.back().name = "python bake_all_the_bread.py";
    stage.draw();
    CHECK(seen_whole(kTerminals));

    stage.resize(480, 600);
    stage.draw();
    CHECK(seen_whole(kTerminals));
}
