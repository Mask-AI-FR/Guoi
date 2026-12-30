// What every list with more rows than room has in common, in the whole window:
// where its bar stands, and that only what can be seen takes a click.
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

// The hit tests of bamboui, which every real click goes through. Those of the
// stage are our own: they would hide a fault of these.
namespace bamboo::input {
NodeId clickable_at(const Frame& frame, float x, float y);
NodeId scrollbar_thumb_at(const Frame& frame, float x, float y);
} // namespace bamboo::input

using namespace guoi;

namespace {

using bamboo::NodeId;

constexpr int kMany = 60; // more rows than any list has room for
constexpr int kCtrlShift = keys::kCtrl | keys::kShift;

// The list on the screen whose name begins like this and that can be scrolled.
NodeId long_list(std::string_view name) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    for (NodeId id = 0; id < frame.node_count(); ++id) {
        const bamboo::Node& node = frame.node(id);
        if (node.scroll_max > 0 && std::string_view(node.scroll_key).starts_with(name)) return id;
    }
    return bamboo::kInvalidNode;
}

bool belongs_to(NodeId id, NodeId list) {
    while (id != bamboo::kInvalidNode && id != list) id = bamboo::detail::frame().node(id).parent;
    return id == list;
}

void check_bar(const std::string& name) {
    INFO("the list: ", name);
    const bamboo::Frame& frame = bamboo::detail::frame();
    const NodeId list = long_list(name);
    REQUIRE(list != bamboo::kInvalidNode);
    float rows_end = 0;
    for (const NodeId row : frame.node(list).children) rows_end = std::max(rows_end, frame.node(row).rect.x + frame.node(row).rect.w);
    const bamboo::Rect bar = frame.node(list).scrollbar_thumb;
    CHECK(rows_end > 0);
    CHECK(rows_end <= bar.x);
    // And it can be taken hold of there.
    CHECK(bamboo::input::scrollbar_thumb_at(frame, bar.x + bar.w / 2, bar.y + bar.h / 2) == list);
}

// How many places outside of the list belong to a row of it all the same.
int places_that_reach_a_hidden_row(NodeId list) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    const bamboo::Rect area = frame.node(list).rect;
    int out = 0;
    for (float y = 1; y < 800; y += 5) {
        if (y >= area.y && y < area.y + area.h) continue;
        for (float x = area.x + 1; x < area.x + area.w; x += 5) {
            if (belongs_to(bamboo::input::clickable_at(frame, x, y), list)) ++out;
        }
    }
    return out;
}

} // namespace

TEST_CASE("the bar of a list stands beside its rows and not over their ends") {
    test::WholeWindow::Files files;
    std::string names;
    for (int i = 0; i < kMany; ++i) {
        files.push_back({"field_" + std::to_string(10 + i) + ".txt", "flour\n"});
        names += "flour_" + std::to_string(10 + i) + " = 1\n";
    }
    files.push_back({"bread.py", names});
    test::WholeWindow window(files);
    if (!window.works()) return;
    check_bar("files");

    window.press('F', kCtrlShift);
    window.type("flour");
    CHECK(window.soon([] { return long_list("search") != bamboo::kInvalidNode; }));
    check_bar("search");

    window.press('P', kCtrlShift);
    check_bar("palette rows");
    window.press(keys::kEscape);

    for (int i = 0; i < kMany; ++i) window.write("../stall_" + std::to_string(10 + i) + "/menu.txt", "tea");
    window.press('O', keys::kCtrl);
    CHECK(window.soon([] { return long_list("place dialog") != bamboo::kInvalidNode; }));
    check_bar("place dialog");
    window.press(keys::kEscape);

    look::open_menu(300, 100, std::vector<look::MenuItem>(kMany, look::MenuItem{.words = "Bread", .shortcut = "Ctrl B", .run = [] {}}));
    window.settle();
    check_bar("look/menu");
    look::close_overlays();

    window.press('K', keys::kCtrl);
    window.type("bread");
    window.press(keys::kEnter);
    window.press(keys::kEnd, keys::kCtrl);
    window.type("flo");
    window.stage().wait(1);
    window.settle();
    check_bar("suggestions");
}

TEST_CASE("a row that is scrolled out of its list takes no click") {
    test::WholeWindow::Files files;
    for (int i = 0; i < kMany; ++i) files.push_back({"field_" + std::to_string(10 + i) + "/harvest.txt", "flour\n"});
    test::WholeWindow window(files);
    if (!window.works()) return;
    // Rows are built a little beyond the edges, so that scrolling is smooth: first
    // below the list, then above it, where the buttons of the side bar are.
    const NodeId at_the_start = long_list("files");
    REQUIRE(at_the_start != bamboo::kInvalidNode);
    CHECK(places_that_reach_a_hidden_row(at_the_start) == 0);
    window.click_in_side_bar("field_10");
    window.press(keys::kEnd);
    const NodeId at_the_end = long_list("files");
    REQUIRE(at_the_end != bamboo::kInvalidNode);
    REQUIRE(bamboo::detail::frame().node(at_the_end).scroll_offset > 10 * look::kRow);
    CHECK(places_that_reach_a_hidden_row(at_the_end) == 0);
}
