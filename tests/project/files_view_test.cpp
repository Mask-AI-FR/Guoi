// The tree of files, used like a person uses it.
#include "keys/keys.hpp"
#include "project/files_desk.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>
#include <thread>

using namespace guoi;
using Desk = test::FilesDesk;

namespace {

constexpr int kF2 = keys::kF1 + 1;

} // namespace

TEST_CASE("a click opens a folder in the tree and a file in the window") {
    Desk desk;
    desk.bakery.write("shop/orders.py");
    desk.bakery.write("shop/prices.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("shop"));
    CHECK_FALSE(desk.stage->shows("orders.py"));
    REQUIRE(desk.stage->click("shop"));
    REQUIRE(desk.sees("orders.py"));
    CHECK(desk.stage->shows("+4 \u22121"));
    REQUIRE(desk.stage->click("prices.py"));
    CHECK(desk.noted("open shop/prices.py"));
    REQUIRE(desk.stage->click("shop"));
    CHECK(desk.loses("orders.py"));
}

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

TEST_CASE("clicking elsewhere takes the name that was typed") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    desk.files->new_file();
    desk.stage->draw();
    desk.stage->type("notes.txt");
    desk.stage->click("orders.py");
    CHECK(desk.sees("notes.txt"));
    CHECK(test::fs::exists(desk.bakery.path / "notes.txt"));
}

TEST_CASE("Delete asks first, then the file is in the trash") {
    Desk desk;
    desk.bakery.write("orders.py", "all orders\n");
    desk.bakery.write("prices.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    desk.stage->click("orders.py");
    desk.stage->press(keys::kDelete);
    REQUIRE(desk.stage->shows("Move orders.py to the trash?"));
    desk.stage->press(keys::kEscape);
    CHECK(test::fs::exists(desk.bakery.path / "orders.py"));
    desk.stage->press(keys::kDelete);
    REQUIRE(desk.stage->click("Move to the trash"));
    CHECK(desk.loses("orders.py"));
    CHECK(desk.noted("deleted orders.py"));
    const auto kept = platform::read_file(desk.bakery.outside / "data/Trash/files/orders.py");
    REQUIRE(kept);
    CHECK(*kept == "all orders\n");
    // The next one has the keyboard now.
    desk.stage->press(keys::kDelete);
    CHECK(desk.stage->shows("Move prices.py to the trash?"));
}

TEST_CASE("the tree is back when the opened folder was deleted and made again") {
    Desk desk;
    desk.bakery.write("old.txt");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("old.txt"));
    test::fs::rename(desk.bakery.path, desk.bakery.outside / "elsewhere");
    CHECK(desk.sees("This folder no longer exists"));
    desk.bakery.write("shop/new.txt");
    CHECK(desk.sees("shop"));
    CHECK(desk.loses("old.txt"));
    desk.bakery.write("later.txt"); // and it is watched as before
    CHECK(desk.sees("later.txt"));
    CHECK(test::soon([&] { return desk.index->files()->size() == 2; }));
}

TEST_CASE("arrows walk through the tree, and letters jump to a name") {
    Desk desk;
    desk.bakery.write("shop/orders.py");
    desk.bakery.write("web/cart.js");
    desk.bakery.write("readme.md");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("readme.md"));
    desk.stage->click("readme.md");
    desk.notes.clear();
    desk.stage->type("sh");
    desk.stage->press(keys::kRight);
    REQUIRE(desk.sees("orders.py"));
    desk.stage->press(keys::kRight);
    desk.stage->press(keys::kEnter);
    CHECK(desk.noted("open shop/orders.py"));
    desk.stage->press(keys::kLeft); // to the folder above
    desk.stage->press(keys::kLeft); // and close it
    CHECK(desk.loses("orders.py"));
    desk.stage->press(keys::kDown);
    desk.stage->press(keys::kEnter);
    CHECK(desk.sees("cart.js"));
}

TEST_CASE("the right arrow goes into a folder, but never past an empty one") {
    Desk desk;
    std::filesystem::create_directory(desk.bakery.path / "drafts");
    desk.bakery.write("readme.md");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("drafts"));
    desk.stage->click("drafts");
    REQUIRE(desk.sees("New file"));
    desk.stage->press(keys::kRight);
    desk.stage->press(keys::kEnter);
    CHECK(desk.loses("New file")); // Enter was still for the folder
    CHECK_FALSE(desk.noted("open readme.md"));
}

TEST_CASE("the menu of a file comes with a key too, and all of it works with the keyboard") {
    Desk desk;
    desk.bakery.write("orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("orders.py"));
    desk.stage->click("orders.py");
    desk.stage->press(keys::kF1 + 9, keys::kShift);
    REQUIRE(desk.stage->shows("Copy path"));
    desk.stage->press(keys::kEscape);
    CHECK_FALSE(desk.stage->shows("Copy path"));
    desk.stage->press(keys::kDown); // the tree has the keyboard again
    desk.stage->press(kF2);
    CHECK(desk.stage->keyboard().ends_with(" name"));
}

TEST_CASE("the menu opens a terminal in the folder, but not for a tree that is gone by then") {
    Desk desk;
    desk.bakery.write("shop/orders.py");
    desk.open();
    if (!desk.stage->works()) return;
    std::string terminal;
    project::FilesView::Hooks hooks;
    hooks.open_terminal = [&terminal](const std::string& folder) { terminal = folder; };
    desk.files = std::make_unique<project::FilesView>(*desk.index, hooks);
    REQUIRE(desk.sees("shop"));
    REQUIRE(desk.stage->right_click("shop"));
    REQUIRE(desk.stage->click("Open a terminal here"));
    CHECK(terminal == (desk.bakery.path / "shop").string());
    terminal.clear();
    REQUIRE(desk.stage->right_click("shop"));
    desk.files = std::make_unique<project::FilesView>(*desk.index, project::FilesView::Hooks{}); // another folder was opened
    REQUIRE(desk.stage->click("Open a terminal here"));
    CHECK(terminal.empty());
}

TEST_CASE("an empty project offers its first file") {
    Desk desk;
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("This folder is empty"));
    REQUIRE(desk.stage->click("New file"));
    desk.stage->type("main.py");
    desk.stage->press(keys::kEnter);
    CHECK(desk.sees("main.py"));
    CHECK(desk.noted("open main.py"));
}

TEST_CASE("a file that is shown elsewhere is found in the tree with its folders open") {
    Desk desk;
    desk.bakery.write("shop/bread/rye.txt");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("shop"));
    desk.files->show(desk.bakery.full("shop/bread/rye.txt"));
    CHECK(desk.sees("rye.txt"));
    CHECK(desk.notes.empty());
}

TEST_CASE("the keyboard can be sent into the tree, to the file that is shown") {
    Desk desk;
    desk.bakery.write("shop/orders.py");
    desk.bakery.write("shop/prices.py");
    desk.bakery.write("readme.md");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("readme.md"));
    desk.files->focus(); // no file is shown, so the first row has it: the folder
    desk.stage->draw();
    desk.stage->press(keys::kRight);
    REQUIRE(desk.sees("orders.py"));
    desk.files->show(desk.bakery.full("shop/orders.py"));
    desk.stage->click("shop");
    REQUIRE(desk.loses("orders.py"));
    desk.files->focus();
    REQUIRE(desk.sees("orders.py"));
    desk.stage->press(keys::kDown);
    desk.stage->press(keys::kEnter);
    CHECK(desk.noted("open shop/prices.py"));
}

TEST_CASE("only the rows on screen are built, and the last one is reached with one key") {
    Desk desk;
    for (int i = 0; i < 3000; ++i) desk.bakery.write("file-" + std::to_string(10000 + i) + ".txt", "");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("file-10000.txt"));
    const std::string words = desk.stage->words();
    CHECK(std::ranges::count(words, '\n') < 60);
    desk.stage->click("file-10000.txt");
    desk.stage->press(keys::kEnd);
    CHECK(desk.sees("file-12999.txt"));
    CHECK_FALSE(desk.stage->shows("file-10000.txt"));
}

TEST_CASE("what somebody looks at stays in place when files come above it") {
    Desk desk;
    for (int i = 0; i < 200; ++i) desk.bakery.write("file-" + std::to_string(100 + i) + ".txt", "");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("file-100.txt"));
    desk.files->show(desk.bakery.full("file-250.txt"));
    REQUIRE(desk.sees("file-250.txt"));
    const float before = desk.stage->place_of("file-250.txt").y;
    desk.bakery.write("a-new-one.txt");
    desk.index->touched({desk.bakery.full("a-new-one.txt")});
    REQUIRE(test::soon([&] { return desk.stage->draw(), desk.index->folder(desk.bakery.path.string()).size() == 201; }));
    desk.stage->draw();
    CHECK(desk.stage->place_of("file-250.txt").y == doctest::Approx(before));
}

// Run with --no-skip. Each step has to fit into one picture of the screen, 16 ms.
TEST_CASE("speed of a folder with 200,000 files" * doctest::skip()) {
    Desk desk;
    const auto time = [](const std::string& what, int times, const auto& act) {
        const auto start = std::chrono::steady_clock::now();
        for (int i = 0; i < times; ++i) act();
        const std::chrono::duration<double, std::milli> all = std::chrono::steady_clock::now() - start;
        MESSAGE(what << ": " << all.count() / times << " ms");
    };
    for (int i = 0; i < 199'999; ++i) std::ofstream(desk.bakery.path / ("file-" + std::to_string(1'000'000 + i) + ".txt"));
    time("until the first files show", 1, [&] {
        desk.open();
        REQUIRE(desk.sees("file-1000000.txt"));
    });
    REQUIRE(test::soon([&] { return desk.index->files()->size() == 199'999; }));
    desk.stage->click("file-1000000.txt");
    time("one drawing", 20, [&] { desk.stage->draw(); });
    time("one row down", 20, [&] { desk.stage->press(keys::kDown); });
    time("to the end and back", 20, [&] { desk.stage->press(keys::kEnd), desk.stage->press(keys::kHome); });
    int number = 0;
    time("show a file from somewhere else", 20, [&] {
        desk.files->show(desk.bakery.full("file-" + std::to_string(1'100'000 + ++number) + ".txt"));
        desk.stage->draw();
    });
    desk.stage->press(keys::kHome);
    // The helpers read the whole folder again. The window must not wait for them.
    double longest = 0;
    time("until a new file shows", 1, [&] {
        std::ofstream(desk.bakery.path / "a-new-one.txt");
        while (!desk.stage->shows("a-new-one.txt")) {
            const auto start = std::chrono::steady_clock::now();
            desk.stage->draw_when_asked();
            const std::chrono::duration<double, std::milli> one = std::chrono::steady_clock::now() - start;
            longest = std::max(longest, one.count());
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });
    MESSAGE("the longest the window was busy meanwhile: " << longest << " ms");
}

// Look at them after changing how the tree looks; run with --no-skip.
TEST_CASE("pictures of the tree" * doctest::skip()) {
    for (const look::Shade shade : {look::Shade::dark, look::Shade::light}) {
        look::choose(shade, look::Accent::green);
        const std::string place = std::string("/tmp/guoi-tree-") + (shade == look::Shade::dark ? "dark" : "light");
        Desk desk;
        for (const char* name : {"shop/orders.py", "shop/a name that is much too long to fit into the side bar.py", "shop/bread/deep/deeper/deepest/rye.txt",
                                 "web/App.tsx", ".gitignore", "readme.md", "Dockerfile"}) {
            desk.bakery.write(name);
        }
        test::fs::create_directory(desk.bakery.path / "empty");
        desk.open();
        if (!desk.stage->works()) return;
        REQUIRE(desk.sees("shop"));
        desk.files->show(desk.bakery.full("shop/bread/deep/deeper/deepest/rye.txt"));
        REQUIRE(desk.sees("rye.txt"));
        desk.stage->click("empty");
        CHECK(desk.stage->save(place + ".png"));
        desk.files->new_file();
        desk.stage->draw();
        desk.stage->type("a:b/");
        CHECK(desk.stage->save(place + "-name.png"));
    }
    look::choose(look::Shade::dark, look::Accent::green);
}
