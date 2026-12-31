#include "look/stage_page.hpp"

#include "keys/keys.hpp"
#include "look/messages.hpp"
#include "support/seen.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace guoi;

namespace {

struct Page {
    std::vector<std::string> pressed;
    std::string search;
    std::string message;
    bool on = false;
    int chosen = 0;
    int entered = 0;
    std::vector<int> looked;

    look::Button named(std::string words) {
        return {.words = words, .click = [this, words] { pressed.push_back(words); }};
    }

    look::Field search_field() {
        look::Field out{.key = "search", .value = search, .hint = "Find", .change = [this](const std::string& text) { search = text; }};
        out.enter = [this] { ++entered; };
        out.clears = true;
        out.look_at_key = [this](int key, int) {
            if (key != keys::kDown) return false;
            looked.push_back(key);
            return true;
        };
        return out;
    }

    bamboo::Element build(bamboo::Ui& ui) {
        bamboo::Element out = bamboo::div().flex_col().w(bamboo::px(320)).gap(8).items_start();
        look::Button off = named("Off");
        off.enabled = false;
        out.child(look::button(ui, named("Run"))).child(look::button(ui, off));
        out.child(look::icon_button(ui, "Terminal", "Show the terminal", [this] { pressed.push_back("terminal"); }));
        out.child(look::check_box(ui, on, "Suggestions", [this](bool now) { on = now; }));
        out.child(look::choice(ui, {"Dark", "Light", "Both"}, chosen, [this](int now) { chosen = now; }));
        out.child(look::field(ui, search_field()).full_width());
        out.child(look::field(ui, {.key = "message", .value = message, .many_lines = true, .height = 70,
                                   .change = [this](const std::string& text) { message = text; }, .enter = [this] { ++entered; }}).full_width());
        return out;
    }
};

} // namespace

TEST_CASE("a label as wide as its words has room for every sign of a name such as __init__.py") {
    constexpr const char* kName = "__init__.py";
    bool by_itself = true; // it takes the room it needs
    test::Stage stage([&by_itself](bamboo::Ui&) {
        const bamboo::Color colour = look::tokens().text;
        return bamboo::div().flex_row().items_start().child(by_itself ? look::label(kName, colour).shrink(0) : look::label_up_to(500, kName, colour));
    });
    if (!stage.works()) return;
    const float needed = stage.place_of(kName).w;
    REQUIRE(needed > 0);
    by_itself = false;
    stage.draw();
    CHECK(stage.place_of(kName).w >= needed);
}

TEST_CASE("Tab goes through all controls that can be used, in the order they are seen") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    std::vector<std::string> way;
    for (int i = 0; i < 7; ++i) {
        stage.press(keys::kTab);
        way.push_back(stage.keyboard());
    }
    CHECK(way == std::vector<std::string>{"look/button/Run", "look/icon/Show the terminal", "look/check/Suggestions", "look/choice/Dark",
                                          "search", "message", "look/button/Run"});
    stage.press(keys::kTab, keys::kShift);
    CHECK(stage.keyboard() == "message");
}

TEST_CASE("Enter and Space press the control that has the keyboard") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.press(keys::kTab);
    stage.press(keys::kEnter);
    stage.press(' ');
    CHECK(page.pressed == std::vector<std::string>{"Run", "Run"});
    stage.press(keys::kTab);
    stage.press(keys::kTab);
    stage.press(' ');
    CHECK(page.on);
}

TEST_CASE("the words of a main button that waits for something can be read, in both looks") {
    for (const look::Shade shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        const look::Button waits{.words = "Commit 2 files", .main = true, .enabled = false, .click = [] {}};
        test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return look::button(ui, waits); }));
        if (stage.works()) {
            stage.draw();
            CHECK(test::painted_in(bamboo::detail::frame(), "Commit 2 files", look::tokens().faint)); // measured in contrast_test.cpp
        }
    }
    look::choose(look::Shade::dark, look::Accent::green);
}

TEST_CASE("arrows move inside a choice and stop at its ends") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    for (int i = 0; i < 4; ++i) stage.press(keys::kTab);
    REQUIRE(stage.keyboard() == "look/choice/Dark");
    for (int i = 0; i < 5; ++i) stage.press(keys::kRight);
    CHECK(page.chosen == 2);
    stage.press(keys::kLeft);
    CHECK(page.chosen == 1);
    stage.press(keys::kHome);
    CHECK(page.chosen == 0);
    stage.click("Light");
    CHECK(page.chosen == 1);
}

TEST_CASE("a click on a button leaves the keyboard in the text") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.click("Find");
    CHECK(stage.keyboard() == "search");
    stage.type("pri");
    stage.click("Run");
    CHECK(page.pressed.size() == 1);
    CHECK(stage.keyboard() == "search");
    stage.type("ce");
    CHECK(page.search == "price");
}

TEST_CASE("a button that is off cannot be pressed") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    REQUIRE(stage.click("Off"));
    CHECK(page.pressed.empty());
}

TEST_CASE("Escape empties a search field first and leaves it only then") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.click("Find");
    stage.type("price");
    stage.press(keys::kEscape);
    CHECK(page.search.empty());
    CHECK(stage.keyboard() == "search");
    stage.press(keys::kEscape);
    CHECK(stage.keyboard().empty());
}

TEST_CASE("a field hands keys over to the one who asked for them") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.click("Find");
    stage.press(keys::kDown);
    CHECK(page.looked == std::vector<int>{keys::kDown});
    stage.press(keys::kEnter);
    CHECK(page.entered == 1);
}

TEST_CASE("in a field with many lines Enter is a new line and Ctrl+Enter is the end") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    stage.press(keys::kTab, keys::kShift);
    REQUIRE(stage.keyboard() == "message");
    stage.type("one");
    stage.press(keys::kEnter);
    stage.type("two");
    CHECK(page.message == "one\ntwo");
    CHECK(page.entered == 0);
    stage.press(keys::kEnter, keys::kCtrl);
    CHECK(page.entered == 1);
}

TEST_CASE("the hint shows only while the field is empty") {
    Page page;
    test::Stage stage(test::with_overlays([&](bamboo::Ui& ui) { return page.build(ui); }));
    if (!stage.works()) return;
    CHECK(stage.shows("Find"));
    stage.click("Find");
    CHECK(stage.shows("Find"));
    stage.type("a");
    CHECK_FALSE(stage.shows("Find"));
}

TEST_CASE("a name is shown whole while there is room, and the folder gives way first") {
    test::Stage stage(test::with_overlays([](bamboo::Ui& ui) {
        bamboo::Element out = bamboo::div().flex_col().w(bamboo::px(200));
        return out.child(look::row(ui, {.words = "prices.py", .place = "a/very/long/way/to/the/folder/of/this/file", .note = "12"}));
    }));
    if (!stage.works()) return;
    const float natural = 58; // "prices.py" in 13 px is a little over 55 wide
    CHECK(stage.place_of("prices.py").w < natural + 4);
    CHECK(stage.place_of("prices.py").w > natural - 6);
    CHECK(stage.place_of("12").x + stage.place_of("12").w <= 220);
}

TEST_CASE("a folder of which only dots would be left is not shown at all") {
    float width = 300;
    test::Stage stage(test::with_overlays([&width](bamboo::Ui& ui) {
        bamboo::Element out = bamboo::div().flex_col().w(bamboo::px(width));
        return out.child(look::row(ui, {.words = "prices.py", .place = "shop/old/things"}));
    }));
    if (!stage.works()) return;
    const float whole = stage.place_of("shop/old/things").w;
    CHECK(whole > 70);
    bool cut = false, gone = false;
    for (; width > 80; width -= 3) {
        stage.draw();
        const float left = stage.shows("shop/old/things") ? stage.place_of("shop/old/things").w : 0;
        CHECK((left == 0 || left >= 20));
        cut = cut || (left > 0 && left < whole - 1);
        gone = gone || left == 0;
        CHECK(stage.place_of("prices.py").w > 52); // the name is whole all the time
    }
    CHECK(cut);
    CHECK(gone);
}

TEST_CASE("a folder with a short name is shown") {
    for (const std::string folder : {"src", "api", "lib", "ui"}) {
        test::Stage stage(test::with_overlays([&folder](bamboo::Ui& ui) {
            bamboo::Element out = bamboo::div().flex_col().w(bamboo::px(300));
            return out.child(look::row(ui, {.words = "routes.go", .place = folder}));
        }));
        if (!stage.works()) return;
        CHECK_MESSAGE(stage.shows(folder), folder);
    }
}

TEST_CASE("what is laid over a row starts at its corner, and the ring of the keyboard moves nothing") {
    bool keyboard = false;
    test::Stage stage([&](bamboo::Ui& ui) {
        bamboo::Element row = look::row(ui, {.words = "shop", .note = "12", .keyboard = keyboard});
        bamboo::Element tick = bamboo::div().absolute().left(0).top(0).h(bamboo::px(look::kRow)).flex_row().items_center();
        return bamboo::div().flex_col().w(bamboo::px(300)).child(row.child(tick.child(look::label("tick", look::tokens().text))));
    });
    if (!stage.works()) return;
    const auto places = [&] { return std::vector{stage.place_of("shop").x, stage.place_of("shop").y, stage.place_of("12").x, stage.place_of("tick").x, stage.place_of("tick").y}; };
    const std::vector<float> before = places();
    CHECK(stage.place_of("shop").x == look::kRowRoom);
    CHECK(stage.place_of("tick").x == 0);
    CHECK(stage.place_of("tick").y == stage.place_of("shop").y);
    keyboard = true;
    stage.draw();
    CHECK(places() == before);
}

TEST_CASE("a name with a limit leaves no hole behind it, short or long") {
    std::string name = "a.py";
    test::Stage stage(test::with_overlays([&name](bamboo::Ui&) {
        bamboo::Element row = bamboo::div().flex_row().gap(8);
        return row.child(look::label_up_to(120, name, look::tokens().text)).child(look::label("next", look::tokens().text));
    }));
    if (!stage.works()) return;
    CHECK(stage.place_of("next").x - stage.place_of(name).x < 60);
    name = "a_name_that_is_longer_than_anybody_has_room_for.py";
    stage.draw();
    CHECK(stage.place_of("next").x - stage.place_of(name).x == doctest::Approx(120 + 8));
}

TEST_CASE("a name with a line break in it stays in its row") {
    std::string words = "two lines.py";
    test::Stage stage(test::with_overlays([&words](bamboo::Ui& ui) {
        bamboo::Element out = bamboo::div().flex_col().w(bamboo::px(300));
        return out.child(look::row(ui, {.words = words, .place = "in " + words, .marks = {{4, 9}}}));
    }));
    if (!stage.works()) return;
    const float name = stage.place_of("two lines.py").h, place = stage.place_of("in two lines.py").h;
    words = "two\nlines.py";
    stage.draw();
    CHECK(stage.place_of("two lines.py").h == name);
    CHECK(stage.place_of("in two lines.py").h == place);
}

TEST_CASE("a name cannot hide a part of itself") {
    test::Stage stage(test::with_overlays([](bamboo::Ui& ui) {
        bamboo::Element out = bamboo::div().flex_col().w(bamboo::px(300));
        out.child(look::row(ui, {.words = "photo\u202Egnp.sh", .place = "in\u200Bside", .marks = {{0, 5}}}));
        return out.child(look::label("two\u2066 lines\nof words", look::tokens().text));
    }));
    if (!stage.works()) return;
    CHECK(stage.shows("photo\uFFFDgnp.sh"));
    CHECK(stage.shows("in\uFFFDside"));
    CHECK(stage.shows("two\uFFFD lines\nof words"));
}

// The end of a name says what kind of file it is, so it must not be the part that is cut.
TEST_CASE("the picture of a sign that nobody can see gets its room in tabs, menus and messages") {
    const std::string seen = "a quite long name for a small photo\uFFFDgnp.sh";
    std::string name = seen;
    test::Stage stage(test::with_overlays([&name](bamboo::Ui&) { return look::label_up_to(400, name, look::tokens().text); }));
    if (!stage.works()) return;
    const auto rooms = [&](const std::string& words) {
        name = words;
        stage.draw();
        std::vector<float> out{stage.place_of(seen).w};
        name = "beside";
        look::open_menu(20, 60, {{.words = words, .run = [] {}}});
        stage.draw();
        out.push_back(stage.place_of(seen).w);
        look::close_overlays();
        look::say(words);
        stage.draw();
        out.push_back(stage.place_of(seen).w);
        look::close_messages();
        return out;
    };
    const std::vector<float> with_pictures = rooms(seen);
    CHECK(*std::ranges::min_element(with_pictures) > 200);
    CHECK(rooms("a quite long name for a small photo\u202Egnp.sh") == with_pictures);
}

TEST_CASE("an empty page keeps the room for its words when its box is low") {
    float height = 400;
    test::Stage stage([&](bamboo::Ui& ui) {
        bamboo::Element box = bamboo::div().flex_col().w(bamboo::px(220)).h(bamboo::px(height)).clip();
        return bamboo::div().size_full().child(box.child(look::empty_state(ui, "Save", "This folder has no history yet. Start one to see what you change.", {.words = "Begin"})));
    });
    if (!stage.works()) return;
    const float roomy = stage.place_of("This folder").h;
    height = 140;
    stage.draw();
    CHECK(stage.place_of("This folder").h == roomy);
    CHECK(stage.place_of("Begin").y > stage.place_of("This folder").y + roomy);
}
