// The letters belong to what lies over the window, whoever asks for the keyboard
// meanwhile. Before, they went into the code behind it.
#include "whole_window.hpp"
#include "window/text_file.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;

namespace {

std::string code(test::WholeWindow& window) { return window.window().texts().front()->text().str(); }

} // namespace

TEST_CASE("a file that is read only now takes no letters from the list, and has the keyboard after it") {
    test::WholeWindow window({{"orders.py", "a = 1\n"}, {"notes.txt", "flour\n"}});
    if (!window.works()) return;
    window.click_in_side_bar("orders.py");
    window.press('K', keys::kCtrl);
    window.type("no");
    window.window().texts().front()->focus(); // as it does when a slow disk has answered
    window.settle();
    window.type("te");
    CHECK(code(window) == "a = 1\n");
    CHECK(window.shows("Search “note” in all files"));
    window.press(keys::kEscape);
    CHECK_FALSE(window.shows("Search “note” in all files"));
    window.type("b");
    CHECK(code(window) == "ba = 1\n");
}

TEST_CASE("after a question over the dialog what is typed goes on in the dialog") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.click_in_side_bar("main.py");
    window.press('S', keys::kCtrl | keys::kAlt);
    REQUIRE(window.shows("Save as"));
    window.click("New folder");
    window.press(keys::kEscape);
    window.type("ca"); // over the name that was suggested
    window.click("New folder");
    window.click("Cancel");
    window.type("ke"); // behind what was typed
    CHECK(code(window) == "print(1)\n");
    window.press(keys::kEnter);
    CHECK_FALSE(window.shows("Save as"));
    CHECK(window.read("cake.py") == "print(1)\n");
}

TEST_CASE("closing the window over the open list asks for a name, and the keyboard is there") {
    test::WholeWindow window({{"orders.py", "a = 1\n"}});
    if (!window.works()) return;
    window.press('N', keys::kCtrl);
    window.type("flour");
    window.press('K', keys::kCtrl);
    CHECK_FALSE(window.window().may_close());
    window.settle();
    window.press(keys::kEnter);
    REQUIRE(window.shows("Save as"));
    window.type("cake");
    window.press(keys::kEnter);
    CHECK(window.read("cake.txt") == "flour");
}
