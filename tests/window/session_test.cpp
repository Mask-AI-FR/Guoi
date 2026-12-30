#include "window/session.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

#include <filesystem>

using namespace guoi::window;
using guoi::test::TemporaryFolder;

TEST_CASE("a folder comes back with its tabs, places and sizes") {
    const TemporaryFolder folder;
    Session before;
    before.tabs = {{folder.write("a.py", "a"), false, {{3, 4}, {3, 9}}}, {folder.write("b.py", "b"), true, {}}};
    before.shown = 1;
    before.layout = Layout{SideView::changes, false, true, 311, 180};
    before.lately = {before.tabs[1].path, before.tabs[0].path};
    before.run = {"npm run dev", true};
    const auto file = session_file(std::filesystem::path(folder.path()) / "sessions", "/home/somebody/bakery");
    write_session(file, before);
    // The name of the project stands in the name of the file.
    CHECK(std::filesystem::status(file.parent_path()).permissions() == std::filesystem::perms::owner_all);

    const Session after = read_session(file);
    REQUIRE(after.tabs.size() == 2);
    CHECK(after.tabs[0].path == before.tabs[0].path);
    CHECK(after.tabs[0].at == before.tabs[0].at);
    CHECK_FALSE(after.tabs[0].guest);
    CHECK(after.tabs[1].guest);
    CHECK(after.shown == 1);
    REQUIRE(after.layout);
    CHECK(after.layout->view == SideView::changes);
    CHECK_FALSE(after.layout->side);
    CHECK(after.layout->terminal);
    CHECK(after.layout->side_width == 311);
    CHECK(after.layout->terminal_height == 180);
    CHECK(after.lately == before.lately);
    CHECK(after.run.command == "npm run dev");
    CHECK(after.run.open_file);
}

TEST_CASE("tabs of files that are gone stay away, and the right one is shown") {
    const TemporaryFolder folder;
    Session before;
    before.tabs = {{folder.write("gone.py", ""), false, {}}, {folder.write("a.py", ""), false, {}}, {folder.write("b.py", ""), false, {}}};
    before.shown = 2;
    const auto file = session_file(folder.path(), "/x");
    write_session(file, before);
    std::filesystem::remove(before.tabs[0].path);
    const Session after = read_session(file);
    REQUIRE(after.tabs.size() == 2);
    CHECK(after.shown == 1);
}

TEST_CASE("a damaged session file opens the folder like the first time") {
    const TemporaryFolder folder;
    CHECK(read_session(folder.path() + "/nothing.json").tabs.empty());
    CHECK(read_session(folder.write("half.json", "{\"tabs\": [{")).tabs.empty());
    const std::string odd = folder.write("odd.json", R"({"tabs": 7, "shown": "x", "layout": [], "lately": {"a": 1}, "run": 4})");
    CHECK(read_session(odd).tabs.empty());
    CHECK_FALSE(read_session(odd).layout);
    CHECK_FALSE(read_session(odd).run.made());
}

TEST_CASE("two folders with the same name have a session each") {
    CHECK(session_file("/s", "/a/bakery") != session_file("/s", "/b/bakery"));
    CHECK(session_file("/s", "/a/bakery") == session_file("/s", "/a/bakery"));
}
