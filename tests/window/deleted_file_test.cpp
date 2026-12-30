// A file that another program deleted while it was open: the text in the window
// is the only copy then, and a crash must not take it away.
#include "whole_window.hpp"
#include "window/text_file.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <string_view>
#include <thread>
#include <vector>

using namespace guoi;

namespace {

const test::WholeWindow::Files kBakery = {{"main.py", "print(1)\n"}, {"notes.txt", "flour\n"}};

void open(test::WholeWindow& window, std::string_view typed) {
    window.press('K', keys::kCtrl);
    window.type(typed);
    window.press(keys::kEnter);
}

// The window looks at the disk when it comes back, and once more for a file that
// is gone: some programs delete a file and write it again.
void come_back(test::WholeWindow& window) {
    window.window().focus_changed(true);
    window.settle();
    window.stage().wait(1);
    window.settle();
}

// The copy for a crash is written when nothing came for a second.
void wait_for_copy(test::WholeWindow& window) {
    std::this_thread::sleep_for(std::chrono::milliseconds(1050));
    window.stage().wait(1.1f);
    window.settle();
}

} // namespace

TEST_CASE("the text of a file that another program deleted is offered after a crash") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "main");
    std::filesystem::remove(window.root() + "/main.py");
    come_back(window);
    REQUIRE(window.shows("deleted"));
    // Words in another text, so that there is something to offer in any case.
    open(window, "notes");
    window.type("two ");
    wait_for_copy(window);
    window.crash();
    REQUIRE(window.shows("Bring back 2 texts?"));
    window.click("Bring back");
    const std::vector<window::TextFile*> texts = window.window().texts();
    CHECK(std::ranges::any_of(texts, [](window::TextFile* file) { return file->text().str() == "print(1)\n"; }));
    CHECK(texts.size() == 2);
}

TEST_CASE("a deleted file that is there again needs no copy any more") {
    test::WholeWindow window(kBakery);
    if (!window.works()) return;
    open(window, "main");
    std::filesystem::remove(window.root() + "/main.py");
    come_back(window);
    wait_for_copy(window);
    window.write("main.py", "print(1)\n");
    come_back(window);
    REQUIRE_FALSE(window.shows("deleted"));
    open(window, "notes");
    window.type("two ");
    wait_for_copy(window);
    window.crash();
    CHECK(window.shows("Bring back one text?"));
}
