// Names typed right in the tree: of new files and folders, and new names for what
// is there. And what becomes of a name when somebody goes on elsewhere.
#include "keys/keys.hpp"
#include "project/files_desk.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using namespace guoi;
using Desk = test::FilesDesk;
using Notes = std::vector<std::string>;

namespace {

constexpr int kF2 = keys::kF1 + 1;

// "New file" was chosen and this was typed, but nobody pressed Enter yet.
void begin_file(Desk& desk, const std::string& name) {
    desk.files->new_file();
    desk.stage->draw();
    desk.stage->type(name);
}

} // namespace

TEST_CASE("a name typed in the tree makes the file, and the folders it needs") {
    Desk desk;
    desk.bakery.write("shop/orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("shop"));
    REQUIRE(desk.stage->right_click("shop"));
    REQUIRE(desk.stage->click("New file"));
    REQUIRE(desk.sees("orders.py")); // the folder opened to show where the file goes
    desk.stage->type("bread/2026/rye.txt");
    desk.stage->press(keys::kEnter);
    CHECK(desk.sees("rye.txt"));
    CHECK(test::fs::is_regular_file(desk.bakery.path / "shop/bread/2026/rye.txt"));
    CHECK(desk.noted("open shop/bread/2026/rye.txt"));
}

TEST_CASE("a new folder can be made with the keyboard alone") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    desk.files->new_folder();
    desk.stage->draw();
    desk.stage->type("bread");
    desk.stage->press(keys::kEnter);
    CHECK(desk.sees("bread"));
    CHECK(test::fs::is_directory(desk.bakery.path / "bread"));
    CHECK(desk.notes.empty()); // a folder is not opened in the window
}

TEST_CASE("a name that is taken says so under the field, and nothing is overwritten") {
    Desk desk;
    desk.bakery.write("orders.py", "all orders\n");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    desk.files->new_file();
    desk.stage->draw();
    desk.stage->type("orders.py");
    CHECK(desk.stage->shows("This name is already taken"));
    desk.stage->press(keys::kEnter);
    CHECK(desk.stage->shows("This name is already taken"));
    CHECK(desk.bakery.text("orders.py") == "all orders\n");
    desk.stage->press(keys::kEscape);
    CHECK_FALSE(desk.stage->shows("This name is already taken"));
    CHECK(desk.notes.empty());
}

TEST_CASE("a file gets a new name with F2, and the window hears of it") {
    Desk desk;
    desk.bakery.write("orders.py", "all orders\n");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    desk.stage->click("orders.py");
    desk.stage->press(kF2);
    desk.stage->type("sales"); // only the name was selected, not ".py"
    desk.stage->press(keys::kEnter);
    CHECK(desk.sees("sales.py"));
    CHECK(desk.loses("orders.py"));
    CHECK(desk.bakery.text("sales.py") == "all orders\n");
    CHECK(desk.noted("moved orders.py sales.py"));
}

TEST_CASE("all of the name of a folder is chosen when it gets a new one, also what looks like an ending") {
    Desk desk;
    desk.bakery.write("v1.2/orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("v1.2"));
    REQUIRE(desk.stage->right_click("v1.2"));
    REQUIRE(desk.stage->click("Rename"));
    desk.stage->type("v2");
    desk.stage->press(keys::kEnter);
    desk.finish();
    CHECK(desk.stage->shows("v2"));
    CHECK(test::fs::exists(desk.bakery.path / "v2/orders.py"));
}

TEST_CASE("clicking another file takes the name that was typed, and shows the file that was clicked") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    begin_file(desk, "notes.txt");
    REQUIRE(desk.stage->click("orders.py"));
    desk.finish();
    CHECK(test::fs::exists(desk.bakery.path / "notes.txt"));
    CHECK(desk.stage->shows("notes.txt"));
    CHECK(desk.notes == Notes{"open orders.py"});
}

TEST_CASE("a right click on a file takes the name that is typed, and the keyboard is in the tree when the menu closes") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.bakery.write("prices.txt");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    begin_file(desk, "notes.txt");
    REQUIRE(desk.stage->right_click("orders.py"));
    desk.finish();
    CHECK(test::fs::exists(desk.bakery.path / "notes.txt"));
    REQUIRE(desk.stage->shows("Copy path"));
    desk.stage->press(keys::kEscape);
    REQUIRE_FALSE(desk.stage->shows("Copy path"));
    desk.stage->press(keys::kDown);
    desk.stage->press(keys::kEnter);
    CHECK(desk.notes == Notes{"open prices.txt"});
}

TEST_CASE("a right click below the last file takes the name that is typed too") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    begin_file(desk, "notes.txt");
    desk.stage->right_click(100, 400);
    desk.finish();
    CHECK(desk.notes == Notes{"open notes.txt"});
    desk.stage->press(keys::kEscape);
    desk.stage->press(keys::kDown);
    desk.stage->press(keys::kEnter);
    CHECK(desk.notes == Notes{"open notes.txt", "open orders.py"});
}

TEST_CASE("a click on the edge of the name that is typed does not end it, and the right button opens no menu there") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    begin_file(desk, "notes");
    const bamboo::Rect name = desk.stage->place_of("notes");
    const float middle = name.y + name.h / 2;
    desk.stage->click(name.x - 4, middle);
    for (const float x : {name.x + 4, name.x - 4}) {
        desk.stage->right_click(x, middle);
        CHECK_FALSE(desk.stage->shows("Copy path"));
    }
    desk.finish();
    desk.stage->type(".txt");
    desk.stage->press(keys::kEnter);
    desk.finish();
    CHECK(desk.notes == Notes{"open notes.txt"});
    CHECK_FALSE(test::fs::exists(desk.bakery.path / "notes"));
}

TEST_CASE("a folder that is closed with a click while a name is typed in it stays closed") {
    Desk desk;
    desk.bakery.write("shop/orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("shop"));
    REQUIRE(desk.stage->right_click("shop"));
    REQUIRE(desk.stage->click("New file"));
    REQUIRE(desk.sees("orders.py"));
    desk.stage->type("notes.txt");
    REQUIRE(desk.stage->click("shop"));
    desk.finish();
    CHECK(test::fs::exists(desk.bakery.path / "shop/notes.txt"));
    CHECK_FALSE(desk.stage->shows("orders.py"));
}

TEST_CASE("clicking below the files takes the name that was typed, and shows the new file") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    begin_file(desk, "notes.txt");
    desk.stage->click(100, 400);
    desk.finish();
    CHECK(test::fs::exists(desk.bakery.path / "notes.txt"));
    CHECK(desk.notes == Notes{"open notes.txt"});
}

TEST_CASE("whoever clicks into a text while a name is typed goes on in that text") {
    Desk desk;
    desk.with_text = true;
    desk.bakery.write("orders.py", "all orders\n");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    SUBCASE("a new name is taken") {
        begin_file(desk, "notes.txt");
        REQUIRE(desk.stage->click("Some text"));
        desk.finish();
        CHECK(test::fs::exists(desk.bakery.path / "notes.txt"));
    }
    SUBCASE("a name that can not be used is forgotten") {
        begin_file(desk, "orders.py");
        REQUIRE(desk.stage->click("Some text"));
        desk.finish();
        CHECK_FALSE(desk.stage->shows("This name is already taken"));
        CHECK(desk.bakery.text("orders.py") == "all orders\n");
    }
    SUBCASE("a name that stays the same changes nothing") {
        desk.stage->click("orders.py");
        desk.stage->press(kF2);
        desk.notes.clear();
        REQUIRE(desk.stage->click("Some text"));
        desk.finish();
        CHECK(desk.bakery.text("orders.py") == "all orders\n");
    }
    CHECK(desk.stage->keyboard() == "text");
    CHECK(desk.notes.empty()); // no other file comes in front of it
}

TEST_CASE("asking for a second new file takes the name typed for the first") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    begin_file(desk, "notes.txt");
    begin_file(desk, "prices.txt");
    desk.stage->press(keys::kEnter);
    desk.finish();
    CHECK(test::fs::exists(desk.bakery.path / "notes.txt"));
    CHECK(test::fs::exists(desk.bakery.path / "prices.txt"));
    CHECK(desk.notes == Notes{"open prices.txt"});
}

TEST_CASE("a name typed in a folder goes along when the folder moves") {
    Desk desk;
    desk.bakery.write("shop/orders.py");
    desk.bakery.write("bread/rye.txt");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("shop"));
    REQUIRE(desk.stage->right_click("shop"));
    REQUIRE(desk.stage->click("New file"));
    REQUIRE(desk.sees("orders.py"));
    desk.stage->type("notes.txt");
    REQUIRE(desk.stage->pick_up("shop"));
    REQUIRE(desk.stage->carry_to("bread"));
    desk.stage->let_go();
    desk.finish();
    desk.stage->press(keys::kEnter);
    desk.finish();
    CHECK(test::fs::exists(desk.bakery.path / "bread/shop/notes.txt"));
    CHECK_FALSE(test::fs::exists(desk.bakery.path / "shop"));
}
