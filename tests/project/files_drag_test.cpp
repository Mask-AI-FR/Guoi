// Moving files in the tree with the mouse.
#include "project/files_desk.hpp"

#include <doctest/doctest.h>

#include <string>

using namespace guoi;
using Desk = test::FilesDesk;

TEST_CASE("a file is moved by dragging it onto a folder, and there is a way back") {
    Desk desk;
    desk.bakery.write("shop/orders.py");
    desk.bakery.write("readme.md", "all about bread\n");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("readme.md"));
    const float before = desk.stage->place_of("shop").x;
    REQUIRE(desk.stage->pick_up("readme.md"));
    REQUIRE(desk.stage->carry_to("shop"));
    CHECK(desk.stage->place_of("shop").x == before); // the mark around it does not push it aside
    desk.stage->let_go();
    REQUIRE(desk.sees("readme.md is in shop now"));
    CHECK(desk.bakery.text("shop/readme.md") == "all about bread\n");
    CHECK(desk.noted("moved readme.md shop/readme.md"));
    CHECK(desk.notes.size() == 1); // letting go is not a click
    REQUIRE(desk.stage->click("Move back"));
    CHECK(desk.loses("readme.md is in shop now"));
    CHECK(desk.noted("moved shop/readme.md readme.md"));
    CHECK(desk.bakery.text("readme.md") == "all about bread\n");
}

TEST_CASE("a dragged file never takes the place of another one") {
    Desk desk;
    desk.bakery.write("shop/readme.md", "the shop\n");
    desk.bakery.write("readme.md", "all about bread\n");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("readme.md"));
    REQUIRE(desk.stage->pick_up("readme.md"));
    REQUIRE(desk.stage->carry_to("shop"));
    desk.stage->let_go();
    CHECK(desk.sees("readme.md stays where it is"));
    CHECK(desk.bakery.text("readme.md") == "all about bread\n");
    CHECK(desk.bakery.text("shop/readme.md") == "the shop\n");
    CHECK(desk.notes.empty());
}

TEST_CASE("a closed folder opens when a dragged file rests on it") {
    Desk desk;
    desk.bakery.write("shop/bread/rye.txt");
    desk.bakery.write("readme.md");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("readme.md"));
    REQUIRE(desk.stage->pick_up("readme.md"));
    REQUIRE(desk.stage->carry_to("shop"));
    desk.stage->wait(0.3f);
    CHECK_FALSE(desk.stage->shows("bread"));
    desk.stage->wait(0.5f);
    REQUIRE(desk.sees("bread"));
    REQUIRE(desk.stage->carry_to("bread"));
    desk.stage->let_go();
    CHECK(desk.sees("readme.md is in bread now"));
    CHECK(test::fs::exists(desk.bakery.path / "shop/bread/readme.md"));
}

TEST_CASE("the folder under a dragged file opens, also while a new name is typed above it") {
    Desk desk;
    desk.bakery.write("api/client.ts");
    desk.bakery.write("shop/bread.txt");
    desk.bakery.write("web/cart.js");
    desk.bakery.write("readme.md");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("readme.md"));
    desk.files->new_file(); // its field pushes all of them down
    desk.stage->draw();
    REQUIRE(desk.stage->pick_up("readme.md"));
    REQUIRE(desk.stage->carry_to("shop"));
    desk.stage->wait(0.8f);
    CHECK(desk.sees("bread.txt"));
    CHECK_FALSE(desk.stage->shows("cart.js"));
    desk.stage->let_go();
    CHECK(desk.sees("readme.md is in shop now"));
}

TEST_CASE("the list rolls on while a file is dragged to its end, and the folder that comes under the pointer gets it") {
    Desk desk;
    for (int i = 10; i < 60; ++i) test::fs::create_directory(desk.bakery.path / ("folder-" + std::to_string(i)));
    desk.bakery.write("folder-10/readme.md");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("folder-10"));
    desk.stage->click("folder-10");
    REQUIRE(desk.sees("readme.md"));
    REQUIRE(desk.stage->pick_up("readme.md"));
    desk.stage->carry_to(60, 498);
    CHECK_FALSE(desk.stage->shows("folder-59"));
    desk.stage->wait(3);
    REQUIRE(desk.stage->shows("folder-59")); // the pointer rests on the last one, which opened
    REQUIRE(desk.stage->shows("New file"));
    desk.stage->let_go();
    CHECK(desk.sees("readme.md is in folder-59 now"));
}
