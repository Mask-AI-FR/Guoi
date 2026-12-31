// Saving and letting go, in the whole window.
#include "platform/process.hpp"
#include "project/support.hpp"
#include "whole_window.hpp"

#include <doctest/doctest.h>

#include <filesystem>
#include <thread>

using namespace guoi;

namespace {

void open(test::WholeWindow& window, std::string_view typed) {
    window.press('K', keys::kCtrl);
    window.type(typed);
    window.press(keys::kEnter);
}

std::string git(const test::WholeWindow& window, std::vector<std::string> words) {
    words.insert(words.begin(), {"git", "-c", "user.name=Ada Test", "-c", "user.email=ada@example.com"});
    return platform::run({.words = std::move(words), .folder = window.root()}).output;
}

// Stamps tell two writes apart by their time and size: another size is enough.
void written_by_somebody_else(const test::WholeWindow& window, const std::string& name, std::string_view text) { window.write(name, text); }

} // namespace

TEST_CASE("a new text asks where to go, and what is typed replaces the name but not its ending") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.press('N', keys::kCtrl);
    window.type("flour and water");
    window.press('S', keys::kCtrl);
    REQUIRE(window.shows("Save as"));
    window.type("notes");
    INFO(window.stage().words());
    CHECK(window.shows("notes.txt"));
    window.press(keys::kEnter);
    CHECK(window.read("notes.txt") == "flour and water");
    CHECK(window.window().tab_names() == std::vector<std::string>{"notes.txt"});
}

// The ending makes it another language, and that a new view of the text.
TEST_CASE("after its first save a new text still has the keyboard") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.press('N', keys::kCtrl);
    window.type("hot = 23");
    window.press('S', keys::kCtrl);
    window.type("oven.py");
    window.press(keys::kEnter);
    window.type("0");
    INFO(window.stage().words());
    CHECK(window.shows("hot = 230"));
}

TEST_CASE("a name typed with its own ending gets no second one") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    window.press('N', keys::kCtrl);
    window.type("hot = 230");
    for (const std::string name : {"oven.py", ".env", "notes.txt"}) {
        window.press('S', keys::kCtrl | keys::kAlt);
        REQUIRE(window.shows("Save as"));
        window.type(name);
        window.press(keys::kEnter);
        INFO(window.stage().words());
        CHECK(window.read(name) == "hot = 230");
        CHECK(window.window().tab_names() == std::vector<std::string>{name});
    }
}

TEST_CASE("saving under a name that exists says so before it happens") {
    test::WholeWindow window({{"main.py", "print(1)\n"}, {"notes.txt", "old"}});
    if (!window.works()) return;
    window.press('N', keys::kCtrl);
    window.type("new");
    window.press('S', keys::kCtrl);
    window.type("notes");
    CHECK(window.shows("notes.txt exists already. Its text will be replaced."));
    CHECK(window.shows("Replace"));
    window.press(keys::kEscape);
    CHECK(window.read("notes.txt") == "old");
    CHECK(window.window().tab_names() == std::vector<std::string>{"New file"});
}

TEST_CASE("a file that somebody else wrote to asks which text to keep, and can be compared") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    open(window, "main");
    window.type("mine ");
    written_by_somebody_else(window, "main.py", "print(1000)\n");
    window.press('S', keys::kCtrl);
    REQUIRE(window.shows("main.py changed on disk"));
    window.click("Compare");
    INFO(window.stage().words());
    CHECK(window.shows("On disk"));
    CHECK(window.shows("Here"));
    CHECK(window.window().tab_names().size() == 2);
    CHECK(window.read("main.py") == "print(1000)\n");

    window.press('W', keys::kCtrl);
    window.press('S', keys::kCtrl);
    window.click("Keep mine");
    CHECK(window.read("main.py") == "mine print(1)\n");
}

TEST_CASE("the text on disk can be taken instead, and undo brings mine back") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    open(window, "main");
    window.type("mine ");
    written_by_somebody_else(window, "main.py", "print(1000)\n");
    window.press('S', keys::kCtrl);
    window.click("Take the one on disk");
    CHECK(window.shows("print(1000)"));
    window.press('Z', keys::kCtrl);
    CHECK(window.shows("mine print(1)"));
}

TEST_CASE("a file outside the folder, which nobody watches, is read again when it is shown") {
    test::WholeWindow window({{"main.py", "print(1)\n"}});
    if (!window.works()) return;
    const std::string outside = window.write("../notes.txt", "old words");
    window.window().dropped({outside});
    window.settle();
    CHECK(window.shows("old words"));
    open(window, "main");
    window.write("../notes.txt", "new words, by somebody else");
    window.press(keys::kTab, keys::kCtrl);
    window.settle();
    CHECK(window.shows("new words, by somebody else"));
}

TEST_CASE("leaving with several unsaved files names them all, and saves them all") {
    test::WholeWindow window({{"a.txt", "a\n"}, {"b.txt", "b\n"}, {"c.txt", "c\n"}});
    if (!window.works()) return;
    for (const std::string_view name : {"a.txt", "b.txt", "c.txt"}) open(window, name);
    window.type("3 ");
    window.press(keys::kTab, keys::kCtrl);
    window.type("1 ");
    CHECK_FALSE(window.window().may_close());
    window.settle();
    CHECK(window.shows("Save 2 files?"));
    CHECK(window.shows("a.txt and c.txt have changes that are lost if you do not save them."));
    window.click("Save");
    CHECK(window.window().may_close());
    CHECK(window.read("a.txt") == "1 a\n");
    CHECK(window.read("b.txt") == "b\n");
    CHECK(window.read("c.txt") == "3 c\n");
}

TEST_CASE("who closes the window in the middle of replacing everywhere does not get half of it") {
    test::WholeWindow window({{"prices.py", "BREAD = 320\n"}, {"readme.md", "BREAD is good\n"}});
    if (!window.works()) return;
    window.press('H', keys::kCtrl | keys::kShift);
    window.type("BREAD");
    REQUIRE(window.soon([&] { return window.shows("2 matches in 2 files"); }));
    REQUIRE(window.click("Replace with"));
    window.type("CAKE");
    window.press(keys::kEnter, keys::kCtrl);
    REQUIRE(window.shows("Replace 2 matches in 2 files?"));
    {
        const test::SlowDisk slow;
        window.stage().press(keys::kEnter);
        CHECK_FALSE(window.window().may_close());
        CHECK(window.read("readme.md") == "BREAD is good\n");
    }
    CHECK(window.soon([&] { return window.read("prices.py") == "CAKE = 320\n" && window.read("readme.md") == "CAKE is good\n"; }));
    window.settle();
    CHECK(window.window().may_close());
}

TEST_CASE("Ctrl+Shift+S saves every text") {
    test::WholeWindow window({{"a.txt", "a\n"}, {"b.txt", "b\n"}});
    if (!window.works()) return;
    open(window, "a.txt");
    window.type("1 ");
    open(window, "b.txt");
    window.type("2 ");
    window.press('S', keys::kCtrl | keys::kShift);
    CHECK(window.read("a.txt") == "1 a\n");
    CHECK(window.read("b.txt") == "2 b\n");
}

TEST_CASE("a folder dropped on the window opens, a file gets a tab") {
    test::WholeWindow window({{"main.py", "print(1)\n"}, {"shop/orders.py", "x = 1\n"}});
    if (!window.works()) return;
    window.window().dropped({window.root() + "/shop/orders.py"});
    window.settle();
    CHECK(window.window().shown_name() == "orders.py");
    window.window().dropped({window.root() + "/shop"});
    window.settle();
    window.settle();
    CHECK(window.window().tab_names().empty());
    CHECK(window.shows("shop"));
    CHECK(window.shows("orders.py"));
    CHECK_FALSE(window.shows("main.py"));
}

TEST_CASE("a commit does not leave out what was typed and not saved") {
    test::WholeWindow window({{"main.py", "print(1)\n"}, {"other.py", "pass\n"}});
    if (!window.works()) return;
    git(window, {"init", "--quiet"});
    git(window, {"config", "user.name", "Ada Test"});
    git(window, {"config", "user.email", "ada@example.com"});
    git(window, {"add", "-A"});
    git(window, {"commit", "--quiet", "-m", "First"});
    window.write("main.py", "print(22)\n");
    window.start_again();

    open(window, "main.py");
    window.type("typed ");
    window.press('G', keys::kCtrl | keys::kShift);
    window.type("Second");
    window.press(keys::kEnter, keys::kCtrl);
    REQUIRE(window.shows("Save main.py first?"));
    window.click("Save and commit");
    CHECK(window.read("main.py") == "typed print(22)\n");
    CHECK(git(window, {"show", "HEAD:main.py"}) == "typed print(22)\n");
    CHECK(git(window, {"log", "-1", "--format=%s"}) == "Second\n");
}
