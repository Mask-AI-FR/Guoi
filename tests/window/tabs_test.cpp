#include "window/tabs.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using guoi::window::Tab;
using guoi::window::TabKind;
using guoi::window::Tabs;

namespace {

Tab file(const std::string& path, bool guest = false) {
    Tab tab;
    tab.path = path;
    tab.guest = guest;
    return tab;
}

std::string order(const Tabs& tabs) {
    std::string out;
    for (const Tab& tab : tabs.all()) out += tab.path + " ";
    return out;
}

} // namespace

TEST_CASE("a new tab opens beside the current one and is shown") {
    Tabs tabs;
    const int a = tabs.add(file("/a"));
    tabs.add(file("/b"));
    tabs.show(a);
    tabs.add(file("/c"));
    CHECK(order(tabs) == "/a /c /b ");
    CHECK(tabs.current()->path == "/c");
}

TEST_CASE("looking at one file after the other leaves a single tab") {
    Tabs tabs;
    tabs.add(file("/kept"));
    tabs.add(file("/one", true));
    tabs.add(file("/two", true));
    const int three = tabs.add(file("/three", true));
    CHECK(order(tabs) == "/kept /three ");
    tabs.keep(three);
    tabs.add(file("/four", true));
    CHECK(order(tabs) == "/kept /three /four ");
}

TEST_CASE("closing a tab goes back to the one used before it") {
    Tabs tabs;
    const int a = tabs.add(file("/a"));
    const int b = tabs.add(file("/b"));
    const int c = tabs.add(file("/c"));
    tabs.show(a);
    tabs.show(c);
    tabs.close(c);
    CHECK(tabs.current()->path == "/a");
    tabs.close(a);
    CHECK(tabs.current()->path == "/b");
    tabs.close(b);
    CHECK(tabs.current() == nullptr);
}

TEST_CASE("closing a tab that is not shown changes nothing on screen") {
    Tabs tabs;
    const int a = tabs.add(file("/a"));
    tabs.add(file("/b"));
    tabs.close(a);
    CHECK(tabs.current()->path == "/b");
}

TEST_CASE("the last closed file can be opened again, newest first") {
    Tabs tabs;
    const int a = tabs.add(file("/a"));
    const int b = tabs.add(file("/b"));
    tabs.close(a);
    tabs.close(b);
    CHECK(tabs.closed_last()->path == "/b");
    CHECK(tabs.closed_last()->path == "/a");
    CHECK_FALSE(tabs.closed_last().has_value());
}

TEST_CASE("a closed file that is open again is not offered") {
    Tabs tabs;
    tabs.close(tabs.add(file("/a")));
    tabs.add(file("/a"));
    CHECK_FALSE(tabs.closed_last().has_value());
}

TEST_CASE("stepping through tabs goes round") {
    Tabs tabs;
    tabs.add(file("/a"));
    tabs.add(file("/b"));
    tabs.add(file("/c"));
    tabs.step(1);
    CHECK(tabs.current()->path == "/a");
    tabs.step(-1);
    CHECK(tabs.current()->path == "/c");
}

TEST_CASE("a tab can be dragged to another place") {
    Tabs tabs;
    const int a = tabs.add(file("/a"));
    tabs.add(file("/b"));
    tabs.add(file("/c"));
    tabs.move(a, 1);
    CHECK(order(tabs) == "/b /a /c ");
    tabs.move(a, 99);
    CHECK(order(tabs) == "/b /c /a ");
}

TEST_CASE("files with the same name show the folder that tells them apart") {
    Tabs tabs;
    tabs.add(file("/p/api/main.go"));
    tabs.add(file("/p/tools/main.go"));
    tabs.add(file("/p/tools/run.go"));
    tabs.add(file("/p/a/x/index.ts"));
    tabs.add(file("/p/b/x/index.ts"));
    const auto names = tabs.names();
    CHECK(names[0].folder == "api");
    CHECK(names[1].folder == "tools");
    CHECK(names[2].folder.empty());
    CHECK(names[3].folder == "a/x");
    CHECK(names[4].folder == "b/x");
}

TEST_CASE("a name with a line break stays in its tab") {
    Tabs tabs;
    tabs.add(file("/p/two\nlines.txt"));
    CHECK(tabs.names()[0].name == "two lines.txt");
}
