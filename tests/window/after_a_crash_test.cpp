// The program ended right behind a save: the file is right, and only the copy of
// its words was still there.
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <string_view>
#include <thread>

using namespace guoi;

namespace {

void type_into(test::WholeWindow& window, std::string_view file, std::string_view words) {
    window.press('K', keys::kCtrl);
    window.type(file);
    window.press(keys::kEnter);
    window.type(words);
}

// The copy for a crash is written when nothing came for a second.
void wait_for_copy(test::WholeWindow& window) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1050));
    window.stage().wait(1.1f);
    window.settle();
}

} // namespace

TEST_CASE("words that are in their file already are not offered after a crash") {
    test::WholeWindow window({{"main.py", "print(1)\n"}, {"notes.txt", "flour\n"}});
    if (!window.works()) return;
    type_into(window, "main", "precious ");
    type_into(window, "notes", "two ");
    wait_for_copy(window);
    window.write("main.py", "precious print(1)\n");
    window.crash();
    REQUIRE(window.shows("Bring back one text?")); // the other one
    window.click("Bring back");
    CHECK(window.shows("two flour"));

    window.write("notes.txt", "two flour\n");
    wait_for_copy(window);
    window.crash();
    CHECK_FALSE(window.shows("Bring back one text?"));
    CHECK(window.read("notes.txt") == "two flour\n");
}
