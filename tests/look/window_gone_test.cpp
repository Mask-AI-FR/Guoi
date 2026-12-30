// A window can be gone while a message of it still waits for its end, or a
// question for its answer.
#include "keys/keys.hpp"
#include "look/keyboard.hpp"
#include "look/stage_page.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;

TEST_CASE("nothing asks a window that is gone") {
    {
        test::Stage stage(test::with_overlays([](bamboo::Ui&) { return bamboo::div(); }));
        if (!stage.works()) return;
        look::say("Saved");
        stage.draw();
        REQUIRE(look::window() != nullptr);
    }
    CHECK(look::window() == nullptr);
}

TEST_CASE("a question that was open in a window that is gone does not mix up the next window") {
    for (const std::string name : {"first", "second"}) {
        test::Stage stage(test::with_overlays([name](bamboo::Ui& ui) { return look::field(ui, {.key = name, .value = name}); }));
        if (!stage.works()) return;
        stage.click(name);
        REQUIRE(stage.keyboard() == name);
        look::ask({.title = "Go on?"});
        stage.draw();
        if (name == "first") continue; // it goes while the question is open
        stage.press(keys::kEscape);
        CHECK(stage.keyboard() == name);
    }
}
