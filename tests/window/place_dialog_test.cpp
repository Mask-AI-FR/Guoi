// The dialog that asks for a folder or a file, in the whole window.
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <filesystem>

using namespace guoi;

TEST_CASE("Ctrl+O opens the folder whose name is typed") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.write("../cafe/menu.txt", "tea");
    window.press('O', keys::kCtrl);
    REQUIRE(window.shows("Open a folder or a file"));
    window.type("caf");
    CHECK(window.shows("Open cafe"));
    window.press(keys::kEnter);
    CHECK(window.shows("menu.txt"));
    CHECK_FALSE(window.shows("main.py"));
}

TEST_CASE("nothing invites to open a name that is not there") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.press('O', keys::kCtrl);
    window.type("zzz");
    CHECK(window.shows("Nothing here has this name"));
    CHECK_FALSE(window.shows("Open zzz"));
    window.press(keys::kEnter);
    CHECK(window.shows("Open a folder or a file"));
    window.press(keys::kEscape);
    CHECK_FALSE(window.shows("Open a folder or a file"));
}

TEST_CASE("Tab walks into folders, and a file can be opened too") {
    test::WholeWindow window({{"shop/orders.py", "orders = 1\n"}});
    if (!window.works()) return;
    window.press('O', keys::kCtrl);
    window.type("bak");
    window.press(keys::kTab);
    window.type("sh");
    window.press(keys::kTab);
    window.type("ord");
    CHECK(window.shows("Open orders.py"));
    window.press(keys::kEnter);
    CHECK(window.window().tab_names() == std::vector<std::string>{"orders.py"});
    CHECK(window.shows("orders = 1"));
}

TEST_CASE("a new folder can be made on the way and opened at once") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.press('O', keys::kCtrl);
    window.click("New folder");
    window.type("stall");
    window.press(keys::kEnter);
    CHECK(std::filesystem::is_directory(std::filesystem::path(window.root()).parent_path() / "stall"));
    REQUIRE(window.shows("Open stall"));
    window.click("Open stall");
    INFO(window.stage().words());
    CHECK_FALSE(window.shows("Open a folder or a file"));
    CHECK_FALSE(window.shows("main.py"));
}
