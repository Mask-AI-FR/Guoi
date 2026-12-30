#include "look/stage_page.hpp"

#include "keys/keys.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;

namespace {

struct Page {
    std::string last;

    std::vector<look::MenuItem> items() {
        const auto run = [this](std::string words) { return [this, words] { last = words; }; };
        return {{.words = "Open", .run = run("open")},
                {.words = "Copy path", .shortcut = "Ctrl Shift C", .run = run("copy")},
                {},
                {.words = "Paste", .enabled = false, .run = run("paste")},
                {.words = "Rename", .run = run("rename")},
                {.words = "Delete", .risky = true, .run = run("delete")}};
    }

    bamboo::Element build(bamboo::Ui& ui) {
        look::Row row{.words = "prices.py"};
        row.menu = [this](float x, float y) { look::open_menu(x, y, items()); };
        bamboo::Element out = bamboo::div().flex_col().w(bamboo::px(300)).gap(6);
        return out.child(look::row(ui, row)).child(look::label("Beside", look::tokens().text));
    }
};

} // namespace

TEST_CASE("a right click opens the menu and a click on an item runs it") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    CHECK_FALSE(look::overlay_open());
    REQUIRE(stage.right_click("prices.py"));
    CHECK(look::overlay_open());
    CHECK(stage.shows("Ctrl Shift C"));
    REQUIRE(stage.click("Copy path"));
    CHECK(page.last == "copy");
    CHECK_FALSE(look::overlay_open());
    CHECK_FALSE(stage.shows("Copy path"));
}

TEST_CASE("the menu follows the arrow keys, steps over what cannot be chosen and goes around") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.right_click("prices.py");
    for (int i = 0; i < 3; ++i) stage.press(keys::kDown); // Open, Copy path, Rename
    stage.press(keys::kEnter);
    CHECK(page.last == "rename");

    stage.right_click("prices.py");
    stage.press(keys::kUp); // from nowhere to the last one
    stage.press(keys::kDown);
    stage.press(keys::kEnter);
    CHECK(page.last == "open");

    stage.right_click("prices.py");
    stage.press(keys::kEnd);
    stage.press(' ');
    CHECK(page.last == "delete");
}

TEST_CASE("a letter jumps to the item that starts with it") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.right_click("prices.py");
    stage.type("r");
    stage.press(keys::kEnter);
    CHECK(page.last == "rename");
    // "Paste" is off: its letter leads nowhere.
    page.last.clear();
    stage.right_click("prices.py");
    stage.type("p");
    stage.press(keys::kEnter);
    CHECK(page.last.empty());
    CHECK(look::overlay_open());
}

TEST_CASE("the menu closes on Escape, on a click beside it and when the window changes its size") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.right_click("prices.py");
    stage.press(keys::kEscape);
    CHECK_FALSE(look::overlay_open());
    stage.right_click("prices.py");
    stage.click(700, 500);
    CHECK_FALSE(look::overlay_open());
    stage.right_click("prices.py");
    stage.resize(800, 500);
    CHECK_FALSE(look::overlay_open());
    CHECK(page.last.empty());
}

TEST_CASE("an item that is off does nothing and leaves the menu open") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.right_click("prices.py");
    stage.click("Paste");
    CHECK(page.last.empty());
    CHECK(look::overlay_open());
}

TEST_CASE("the menu stays inside the window") {
    test::Stage stage(test::with_overlays([](bamboo::Ui&) { return bamboo::div(); }), 500, 400);
    if (!stage.works()) return;
    Page page;
    for (const auto& [x, y] : {std::pair{495.f, 395.f}, std::pair{2.f, 395.f}, std::pair{495.f, 3.f}, std::pair{250.f, 200.f}}) {
        look::open_menu(x, y, page.items());
        stage.draw();
        for (const char* words : {"Open", "Delete", "Ctrl Shift C"}) {
            const bamboo::Rect place = stage.place_of(words);
            CAPTURE(words);
            CHECK(place.x >= 0);
            CHECK(place.y >= 0);
            CHECK(place.x + place.w <= 500);
            CHECK(place.y + place.h <= 400);
        }
    }
    look::close_overlays();
}

TEST_CASE("a menu that is higher than the window scrolls along with the arrow keys") {
    test::Stage stage(test::with_overlays([](bamboo::Ui&) { return bamboo::div(); }), 500, 320);
    if (!stage.works()) return;
    std::string last;
    std::vector<look::MenuItem> items;
    for (const char* words : {"Bread", "Cake", "Dough", "Eggs", "Flour", "Grain", "Honey", "Icing", "Jam", "Knead", "Loaf", "Muffin"}) {
        items.push_back({.words = words, .run = [&last, words] { last = words; }});
        items.push_back({});
    }
    const auto seen = [&](const char* words) {
        const bamboo::Rect place = stage.place_of(words);
        return stage.shows(words) && place.y >= 8 && place.y + place.h <= 312; // the edges of the menu
    };
    look::open_menu(20, 20, items);
    stage.draw();
    CHECK(seen("Bread"));
    CHECK_FALSE(seen("Muffin"));
    for (const char* words : {"Bread", "Cake", "Dough", "Eggs", "Flour", "Grain", "Honey", "Icing", "Jam", "Knead", "Loaf", "Muffin", "Bread"}) {
        stage.press(keys::kDown);
        CAPTURE(words);
        CHECK(seen(words));
    }
    stage.press(keys::kUp); // around, to the last one
    CHECK(seen("Muffin"));
    stage.press(keys::kEnter);
    CHECK(last == "Muffin");
    // The next one begins at its beginning.
    look::open_menu(20, 20, items);
    stage.draw();
    CHECK(seen("Bread"));
    stage.type("j");
    CHECK(seen("Jam"));
    look::close_overlays();
}

TEST_CASE("a menu under the right end of a button ends there, however short its words are") {
    test::Stage stage(test::with_overlays([](bamboo::Ui&) { return bamboo::div(); }), 500, 400);
    if (!stage.works()) return;
    const auto end_of_shortcut = [&](float right, const char* words) {
        look::open_menu_ending_at(right, 40, {{.words = words, .shortcut = "F5", .run = [] {}}});
        stage.draw();
        const bamboo::Rect place = stage.place_of("F5");
        return place.x + place.w;
    };
    const float end = end_of_shortcut(400, "Run");
    CHECK(end > 400 - 20); // the edge of the menu and the space in a row
    CHECK(end < 400);
    CHECK(end_of_shortcut(400, "Run this file with the words it takes") == doctest::Approx(end));
    // Too far to the left for its words: it stays in the window instead.
    CHECK(end_of_shortcut(60, "Run") > 60);
    CHECK(stage.place_of("Run").x > 0);
    look::close_overlays();
}

TEST_CASE("the pointer that only rests on a menu does not take the choice back from the arrow keys") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.right_click("prices.py");
    stage.hover("Open");
    stage.press(keys::kDown);
    stage.press(keys::kEnter);
    CHECK(page.last == "copy");
}
