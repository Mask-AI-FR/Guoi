// The list of results stays true while files change, on the disk and in the editor.
#include "keys/keys.hpp"
#include "project/search_desk.hpp"

#include <doctest/doctest.h>

#include <chrono>
#include <filesystem>
#include <string>
#include <thread>

using namespace guoi;
using Desk = test::SearchDesk;

TEST_CASE("the results follow files that change on disk") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.bakery.write("shop/orders.py", "price = 1\n");
    CHECK(desk.sees("3 matches in 3 files"));
    std::filesystem::remove(desk.bakery.full("shop/prices.py"));
    CHECK(desk.sees("2 matches in 2 files"));
    std::filesystem::rename(desk.bakery.full("web"), desk.bakery.full("old"));
    CHECK(desk.loses("web"));
    CHECK(desk.stage->shows("2 matches in 2 files"));
}

TEST_CASE("a file that gets its first match comes into the list, and so does one in a new folder") {
    Desk desk;
    desk.bakery.write("readme.md", "Bread and cakes\n");
    desk.bakery.write(".gitignore", "*.log\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("oven");
    REQUIRE(desk.sees("Nothing found"));
    desk.bakery.write("build.log", "oven\n"); // hidden, so it stays out
    desk.bakery.write("readme.md", "Bread and cakes from our oven\n");
    CHECK(desk.sees("1 match in 1 file"));
    desk.bakery.write("kitchen/tools/list.txt", "the oven\n");
    CHECK(desk.sees("2 matches in 2 files"));
    desk.bakery.write(".gitignore", "kitchen/\n"); // hides one, and shows another
    CHECK(desk.loses("list.txt"));
    CHECK(desk.sees("build.log"));
    CHECK(desk.stage->shows("2 matches in 2 files"));
}

TEST_CASE("the results follow what somebody types in an open file, and takes back") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    desk.open_files[desk.bakery.full("shop/orders.py")] = {text::Text(desk.bakery.text("shop/orders.py")), false};
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.type_in("shop/orders.py", "price\n# two\n" + desk.bakery.text("shop/orders.py"));
    REQUIRE(desk.sees("6 matches in 3 files"));
    REQUIRE(desk.stage->click("return price * 1.2"));
    CHECK(desk.noted("open shop/orders.py 5:11-16")); // where it is now
    desk.take_back("shop/orders.py");
    CHECK(desk.sees("5 matches in 3 files"));
    desk.type_in("shop/orders.py", "nothing\n");
    CHECK(desk.sees("2 matches in 2 files"));
    desk.take_back("shop/orders.py");
    CHECK(desk.sees("5 matches in 3 files"));
}

TEST_CASE("a file gets into the list with the first match that is typed in it") {
    Desk desk;
    desk.bakery.write(".gitignore", "*.log\n");
    desk.bakery.write("build.log", "\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("oven");
    REQUIRE(desk.sees("Nothing found"));
    desk.type_in("build.log", "oven\n"); // hidden, so it stays out
    desk.type_in("shop/prices.py", "ove");
    desk.type_in("shop/prices.py", "oven");
    CHECK(desk.sees("1 match in 1 file"));
    CHECK(desk.stage->shows("prices.py"));
}

TEST_CASE("after Stop a change does not begin the search again, but the list stays true") {
    Desk desk;
    desk.bakery.write("a.txt", "flour1\n");
    desk.bakery.write("slow.txt", std::string(200'000, 'x') + "\n"); // seconds for this pattern
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("(?:[a-z][a-z])+[0-9]");
    desk.stage->press('R', keys::kAlt);
    // Not with sees(), which would wait until the slow file is given up.
    for (int i = 0; i < 300 && !(desk.stage->shows("Stop") && desk.stage->shows("1 match in 1 file")); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        platform::run_window_tasks();
        desk.stage->wait(0.1f);
        desk.stage->draw();
    }
    REQUIRE(desk.stage->shows("1 match in 1 file")); // the slow file does not hold it back
    REQUIRE(desk.stage->click("Stop"));
    REQUIRE(desk.sees("You stopped the search, so there may be more."));
    desk.bakery.write("b.txt", "four4\n");
    desk.bakery.write(".gitignore", "*.log\n");
    desk.bakery.write("a.txt", "flour1\nfour4\n");
    CHECK(desk.sees("2 matches in 1 file"));
    desk.stage->wait(0.5f);
    CHECK(desk.stage->shows("You stopped the search"));
    CHECK_FALSE(desk.stage->shows("b.txt"));
}
