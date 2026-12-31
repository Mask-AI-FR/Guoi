#include "look/themes.hpp"
#include "look/widgets.hpp"
#include "support/stage.hpp"

#include <doctest/doctest.h>

#include <set>
#include <string>

using namespace guoi;

namespace {

bool same(bamboo::Color a, bamboo::Color b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

struct RestoreTheme {
    std::string before = std::string(look::theme_id());
    ~RestoreTheme() { look::choose(before); }
};

} // namespace

TEST_CASE("all sixteen themes have unique names and dark ones stand before light ones") {
    const auto all = look::themes();
    REQUIRE(all.size() == 16);
    std::set<std::string> ids, names;
    bool seen_light = false;
    int dark = 0, light = 0;
    for (const look::Theme& theme : all) {
        CHECK_FALSE(theme.id.empty());
        CHECK_FALSE(theme.name.empty());
        CHECK(ids.insert(std::string(theme.id)).second);
        CHECK(names.insert(std::string(theme.name)).second);
        if (theme.shade == look::Shade::dark) {
            CHECK_FALSE(seen_light);
            ++dark;
        } else {
            seen_light = true;
            ++light;
        }
        CHECK(look::find_theme(theme.id) == &theme);
    }
    CHECK(dark == 12);
    CHECK(light == 4);
    CHECK(look::find_theme(look::kDefaultDark) != nullptr);
    CHECK(look::find_theme(look::kDefaultLight) != nullptr);
    CHECK(look::find_theme("not-a-theme") == nullptr);
}

TEST_CASE("choosing a theme changes every colour, and an unknown name falls back to the default dark one") {
    const RestoreTheme restore;
    look::choose("maskai");
    CHECK(look::theme_id() == "maskai");
    CHECK(look::shade() == look::Shade::dark);
    CHECK(same(look::tokens().frame, bamboo::rgb(0x061124)));
    CHECK(same(look::terminal_letters(4), bamboo::rgb(0x5cb6ff)));

    look::choose("rice");
    CHECK(look::theme_id() == "rice");
    CHECK(look::shade() == look::Shade::light);
    CHECK(same(look::tokens().slab, bamboo::rgb(0xf9f5ea)));
    CHECK(same(look::code_colour(syntax::Kind::keyword), bamboo::rgb(0x8b3a72)));

    look::choose("github-light");
    CHECK_FALSE(same(look::tokens().lead, look::tokens().here));
    look::choose("ink");
    CHECK(same(look::tokens().folder, look::tokens().soft));

    look::choose("no-such-theme");
    CHECK(look::theme_id() == look::kDefaultDark);
    CHECK(look::shade() == look::Shade::dark);
    CHECK_FALSE(same(look::code_colour(syntax::Kind::parameter), look::code_colour(syntax::Kind::variable)));
    CHECK_FALSE(same(look::code_colour(syntax::Kind::property), look::code_colour(syntax::Kind::variable)));
}

TEST_CASE("diff counts in a row note are green and red, while a shortcut keeps its quiet colour") {
    const RestoreTheme restore;
    look::choose(look::kDefaultDark);
    const auto view = [](bamboo::Ui& ui) {
        bamboo::Element root = bamboo::div().flex_col().size_full().bg(look::tokens().frame);
        root.child(look::row(ui, {.words = "orders.py", .note = "+14 \u221211"}));
        root.child(look::row(ui, {.words = "Bigger text", .note = "Ctrl +", .raised = true}));
        return root;
    };
    test::Stage stage(view, 400, 120);
    if (!stage.works()) return;
    const bamboo::Frame& frame = bamboo::detail::frame();
    bool saw_added = false, saw_removed = false, saw_shortcut = false;
    for (bamboo::NodeId id = 0; id < frame.node_count(); ++id) {
        const bamboo::Node& node = frame.node(id);
        if (node.text == "+14 \u221211") {
            REQUIRE(node.runs.size() == 2);
            saw_added = same(node.runs[0].color, look::tokens().added_sign);
            saw_removed = same(node.runs[1].color, look::tokens().removed_sign);
        }
        if (node.text == "Ctrl +") {
            CHECK(node.runs.empty());
            saw_shortcut = true;
        }
    }
    CHECK(saw_added);
    CHECK(saw_removed);
    CHECK(saw_shortcut);
}
