#include "look/stage_page.hpp"

#include "keys/keys.hpp"
#include "platform/tasks.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;

namespace {

bamboo::Element nothing(bamboo::Ui&) { return bamboo::div(); }

bamboo::Element with_tip(bamboo::Ui& ui) {
    return look::button(ui, {.words = "Run", .tip = "Run main.py", .click = [] {}});
}

} // namespace

TEST_CASE("a message goes away after a few seconds, a problem stays longer") {
    test::Stage stage(test::with_overlays(nothing));
    if (!stage.works()) return;
    look::say("Saved");
    look::say("Not saved", true);
    stage.draw();
    CHECK(stage.shows("Saved"));
    stage.wait(4.5f);
    CHECK_FALSE(stage.shows("Saved"));
    CHECK(stage.shows("Not saved"));
    stage.wait(4);
    CHECK_FALSE(stage.shows("Not saved"));
}

TEST_CASE("what is said before the window is there waits for it, and has its full time then") {
    look::close_overlays();
    look::say("settings.json: the value of \"code_size\" makes no sense", true);
    platform::run_window_tasks(); // the first thing a new window does
    test::Stage stage([](bamboo::Ui& ui) { return look::overlays(ui); });
    if (!stage.works()) return look::close_overlays();
    CHECK(stage.shows("makes no sense"));
    stage.wait(7);
    CHECK(stage.shows("makes no sense"));
    stage.wait(2);
    CHECK_FALSE(stage.shows("makes no sense"));
}

TEST_CASE("a message stays while the pointer is on it") {
    test::Stage stage(test::with_overlays(nothing));
    if (!stage.works()) return;
    look::say("Saved 3 files");
    stage.draw();
    REQUIRE(stage.hover("Saved 3 files"));
    stage.wait(20);
    CHECK(stage.shows("Saved 3 files"));
    stage.hover(10, 10);
    stage.wait(2);
    CHECK_FALSE(stage.shows("Saved 3 files"));
}

TEST_CASE("messages stand above each other, and the same one is shown once") {
    test::Stage stage(test::with_overlays(nothing));
    if (!stage.works()) return;
    look::say("First");
    look::say("Second");
    look::say("First");
    stage.draw();
    const std::string words = stage.words();
    CHECK(words.find("First") == words.rfind("First"));
    CHECK(stage.place_of("Second").y < stage.place_of("First").y);
    // More than a few would cover the window.
    for (int i = 0; i < 9; ++i) look::say("Number " + std::to_string(i));
    stage.draw();
    CHECK(stage.shows("Number 8"));
    CHECK_FALSE(stage.shows("Number 4"));
}

TEST_CASE("the button of a message runs what it says and closes it") {
    test::Stage stage(test::with_overlays(nothing));
    if (!stage.works()) return;
    int back = 0;
    look::say_with_action("Undid the changes", false, "Get them back", [&] { ++back; });
    stage.draw();
    REQUIRE(stage.click("Get them back"));
    CHECK(back == 1);
    CHECK_FALSE(stage.shows("Undid the changes"));
}

TEST_CASE("a message with a button stays as long as a problem: one reads it and decides") {
    test::Stage stage(test::with_overlays(nothing));
    if (!stage.works()) return;
    look::say_with_action("Undid the changes", false, "Get them back", [] {});
    stage.draw();
    stage.wait(6);
    CHECK(stage.shows("Get them back"));
    stage.wait(3);
    CHECK_FALSE(stage.shows("Get them back"));
}

TEST_CASE("no tip comes because a question went away and the pointer happens to be there") {
    test::Stage stage(test::with_overlays(with_tip));
    if (!stage.works()) return;
    stage.hover("Run");
    look::ask({.title = "Delete it?", .answers = {{.words = "Cancel"}}});
    stage.draw();
    REQUIRE(stage.shows("Delete it?"));
    stage.press(keys::kEscape);
    REQUIRE_FALSE(stage.shows("Delete it?"));
    stage.wait(2);
    CHECK_FALSE(stage.shows("Run main.py"));
    // Pointed at again, it is meant.
    stage.hover(400, 400);
    stage.hover("Run");
    stage.wait(1);
    CHECK(stage.shows("Run main.py"));
}

TEST_CASE("a tip comes after half a second and leaves with the pointer") {
    test::Stage stage(test::with_overlays(with_tip));
    if (!stage.works()) return;
    stage.hover("Run");
    CHECK_FALSE(stage.shows("Run main.py"));
    stage.wait(0.3f);
    CHECK_FALSE(stage.shows("Run main.py"));
    stage.wait(0.3f);
    CHECK(stage.shows("Run main.py"));
    stage.hover(400, 400);
    CHECK_FALSE(stage.shows("Run main.py"));
}

TEST_CASE("a tip is gone with the click and does not come back while the pointer rests") {
    test::Stage stage(test::with_overlays(with_tip));
    if (!stage.works()) return;
    stage.hover("Run");
    stage.wait(1);
    REQUIRE(stage.shows("Run main.py"));
    stage.click("Run");
    CHECK_FALSE(stage.shows("Run main.py"));
    stage.wait(2);
    CHECK_FALSE(stage.shows("Run main.py"));
}

TEST_CASE("a tip stays away from everything that was clicked, not only from buttons") {
    int clicks = 0;
    // As a row of a list or a tab: the tip on the words, the click on all of it.
    test::Stage stage(test::with_overlays([&clicks](bamboo::Ui& ui) {
        bamboo::Element words = look::label("prices.py", look::tokens().text);
        look::tip(ui, words, "In the folder shop");
        return bamboo::div().flex_row().on_click([&clicks] { ++clicks; }).child(words);
    }));
    if (!stage.works()) return;
    REQUIRE(stage.hover("prices.py"));
    stage.wait(0.3f);
    stage.click("prices.py");
    CHECK(clicks == 1);
    stage.wait(1);
    CHECK_FALSE(stage.shows("In the folder shop"));
    stage.hover(600, 500);
    stage.hover("prices.py");
    stage.wait(1);
    CHECK(stage.shows("In the folder shop"));
    // The next press takes it away as well.
    stage.click("prices.py");
    CHECK_FALSE(stage.shows("In the folder shop"));
}

TEST_CASE("a button that is switched off says why, also when somebody clicks it") {
    test::Stage stage(test::with_overlays([](bamboo::Ui& ui) {
        return look::button(ui, {.words = "Commit", .enabled = false, .tip = "Write what you changed first"});
    }));
    if (!stage.works()) return;
    REQUIRE(stage.click("Commit"));
    stage.wait(1);
    CHECK(stage.shows("Write what you changed first"));
    stage.click("Commit");
    CHECK(stage.shows("Write what you changed first"));
}

TEST_CASE("a pressed button may say something else, its tip stays away all the same") {
    bool saving = false;
    test::Stage stage(test::with_overlays([&saving](bamboo::Ui& ui) {
        return look::button(ui, {.words = saving ? "Saving" : "Save", .tip = saving ? "Wait a moment" : "Ctrl S", .click = [&saving] { saving = true; }});
    }));
    if (!stage.works()) return;
    stage.hover("Save");
    stage.wait(1);
    REQUIRE(stage.shows("Ctrl S"));
    stage.click("Save");
    stage.wait(2);
    CHECK_FALSE(stage.shows("Wait a moment"));
    stage.hover(400, 400);
    stage.hover("Saving");
    stage.wait(1);
    CHECK(stage.shows("Wait a moment"));
}

TEST_CASE("a tip goes with the thing it was about, also while the pointer rests") {
    bool there = true;
    test::Stage stage(test::with_overlays([&there](bamboo::Ui& ui) { return there ? with_tip(ui) : nothing(ui); }));
    if (!stage.works()) return;
    stage.hover("Run");
    stage.wait(1);
    REQUIRE(stage.shows("Run main.py"));
    there = false;
    stage.draw();
    stage.draw();
    CHECK_FALSE(stage.shows("Run main.py"));
}

TEST_CASE("a tip does not come for something that left before it was shown") {
    bool there = true;
    test::Stage stage(test::with_overlays([&there](bamboo::Ui& ui) { return there ? with_tip(ui) : nothing(ui); }));
    if (!stage.works()) return;
    stage.hover("Run");
    stage.wait(0.2f);
    there = false;
    stage.draw();
    stage.wait(1);
    stage.draw(); // does what was left for later, as a window does by itself
    CHECK_FALSE(stage.shows("Run main.py"));
}

TEST_CASE("a tip shows every sign of a name, also one without a shape") {
    test::Stage stage(test::with_overlays([](bamboo::Ui& ui) { return look::button(ui, {.words = "Open", .tip = "photo\u202Egnp.sh", .click = [] {}}); }));
    if (!stage.works()) return;
    stage.hover("Open");
    stage.wait(1);
    CHECK(stage.shows("photo\uFFFDgnp.sh"));
}

TEST_CASE("a tip near the edge of the window is not cut off") {
    test::Stage stage(test::with_overlays([](bamboo::Ui& ui) {
        bamboo::Element corner = bamboo::div().absolute().right(2).bottom(2);
        return corner.child(look::icon_button(ui, "Terminal", "Show the terminal with everything that runs in it", [] {}));
    }), 400, 300);
    if (!stage.works()) return;
    stage.hover(384, 284);
    stage.wait(1);
    const bamboo::Rect place = stage.place_of("Show the terminal");
    REQUIRE(place.w > 0);
    CHECK(place.x >= 0);
    CHECK(place.x + place.w <= 400);
    CHECK(place.y + place.h <= 300);
}
