// What every list has in common, in the whole window: where its bar stands when it has
// more rows than room, that only what can be seen takes a click, and that the mouse
// icon says where one can click.
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

// The hit tests of bamboui, which every real click goes through. Those of the
// stage are our own: they would hide a fault of these.
namespace bamboo::input {
NodeId hit_test(const Frame& frame, float x, float y);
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

// Something there, or around it, says which mouse icon it wants.
bool asks_for_an_icon(NodeId id) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    while (id != bamboo::kInvalidNode && frame.node(id).cursor == bamboo::Cursor::Auto) id = frame.node(id).parent;
    return id != bamboo::kInvalidNode;
}

// A box that only keeps clicks from what lies below it asks for the arrow itself.
bool does_something(NodeId button) {
    return button != bamboo::kInvalidNode && bamboo::detail::frame().node(button).cursor != bamboo::Cursor::Arrow;
}

// The sign for text where there is no text, or no hand where a click does something.
std::vector<bamboo::Rect> places_with_a_wrong_icon() {
    const bamboo::Frame& frame = bamboo::detail::frame();
    std::vector<bamboo::Rect> out;
    for (float y = 3; y < 800; y += 7) {
        for (float x = 3; x < 1280; x += 13) {
            const NodeId hit = bamboo::input::hit_test(frame, x, y);
            const bamboo::Cursor icon = test::mouse_icon_at(frame, x, y);
            const bool no_text = icon == bamboo::Cursor::IBeam && !asks_for_an_icon(hit);
            const bool no_hand = icon == bamboo::Cursor::Arrow && does_something(bamboo::input::clickable_at(frame, x, y));
            if (no_text || no_hand) out.push_back({x, y, 0, 0});
        }
    }
    return out;
}

void check_icons(const std::string& open) {
    const std::vector<bamboo::Rect> wrong = places_with_a_wrong_icon();
    const bamboo::Rect first = wrong.empty() ? bamboo::Rect{} : wrong.front();
    CHECK_MESSAGE(wrong.empty(), open, ": ", wrong.size(), " places, the first at ", first.x, ", ", first.y);
}

// Beside what lies over the window a click only closes it: an arrow, wherever that is.
void check_beside(const std::string& open) {
    INFO("open is ", open);
    CHECK(test::mouse_icon_at(bamboo::detail::frame(), 1100, 700) == bamboo::Cursor::Arrow);
}

} // namespace

TEST_CASE("the mouse is a hand wherever a click does something, and the sign for text only on text") {
    test::WholeWindow window({{"bread.py", "flour = 1\n"}, {"shop/orders.py", "flour = 2\n"}});
    if (!window.works()) return;
    check_icons("the tree of files");
    window.click_in_side_bar("bread.py");
    check_icons("a file");
    window.press('F', kCtrlShift);
    window.type("flour");
    CHECK(window.soon([&window] { return window.shows("orders.py"); }));
    check_icons("what was found");
    window.press('K', keys::kCtrl);
    check_icons("the list of Ctrl+K");
    check_beside("the list of Ctrl+K");
    window.press(keys::kEscape);
    window.press('O', keys::kCtrl);
    check_icons("the dialog to open something");
    window.press(keys::kEscape);
    window.press(',', keys::kCtrl);
    REQUIRE(window.shows("Accent colour"));
    check_icons("the settings");
    look::open_menu(300, 100, {{.words = "Bread", .run = [] {}}, {}, {.words = "Cake", .run = [] {}}});
    window.settle();
    check_icons("a menu");
    check_beside("a menu");
    look::close_overlays();
    look::ask({.title = "Bake it?", .answers = {{.words = "Bake", .main = true}}});
    window.settle();
    check_icons("a question");
    check_beside("a question");
}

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
    check_icons("suggestions");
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
