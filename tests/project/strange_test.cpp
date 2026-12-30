// A folder full of what no project should hold. Whoever opens one of these
// things in the wrong way waits for ever, reads for ever, or breaks.
#include "keys/keys.hpp"
#include "project/files_desk.hpp"
#include "project/search_desk.hpp"

#include <doctest/doctest.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <filesystem>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace guoi;
namespace fs = std::filesystem;

namespace {

// All of them hold "price" once, and all can be changed.
const std::vector<std::string> kNames = {
    "line\nbreak.txt", "tab\tand\x1b[31mred.txt", "\xff\xfeno letters\xc3.txt", " ", "-rf", "$(date);'\".txt",
    "\u202Etxt.exe", "\U0001F950.txt", std::string(251, 'n') + ".txt", "a%20b,c.txt"};

// No std::ofstream: opening a pipe with it would wait for ever, and that is
// what this is about.
void write_plainly(const fs::path& path, const std::string& words) {
    std::FILE* file = std::fopen(path.c_str(), "wx");
    REQUIRE(file);
    std::fputs(words.c_str(), file);
    std::fclose(file);
}

void make_things_that_never_end(const fs::path& folder) {
    fs::create_directories(folder / "inside");
    REQUIRE(::mkfifo((folder / "pipe.txt").c_str(), 0600) == 0);
    REQUIRE(::mkfifo((folder / "inside/.gitignore").c_str(), 0600) == 0);
    REQUIRE(::mkfifo((folder / "inside/.git").c_str(), 0600) == 0);
    write_plainly(folder / "inside/plain.txt", "price\n");
    fs::create_symlink("/dev/zero", folder / "endless.txt");
    fs::create_symlink("circle.txt", folder / "circle.txt");
    sockaddr_un address{.sun_family = AF_UNIX, .sun_path = {}};
    const std::string socket_path = (folder / "socket.txt").string();
    REQUIRE(socket_path.size() < sizeof address.sun_path);
    std::ranges::copy(socket_path, address.sun_path);
    const int socket = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    REQUIRE(::bind(socket, reinterpret_cast<const sockaddr*>(&address), sizeof address) == 0);
    ::close(socket);
    // A terabyte of nothing takes no room on the disk.
    write_plainly(folder / "huge.txt", "");
    fs::resize_file(folder / "huge.txt", 1ull << 40);
    write_plainly(folder / "locked.txt", "price\n");
    fs::permissions(folder / "locked.txt", fs::perms::none);
}

// Longer than the system takes in one piece, so nobody can go to its end.
void make_deep_folders(const fs::path& folder) {
    int here = ::open(folder.c_str(), O_DIRECTORY | O_RDONLY | O_CLOEXEC);
    const std::string name(250, 'd');
    for (int depth = 0; depth < 20; ++depth) {
        REQUIRE(::mkdirat(here, name.c_str(), 0700) == 0);
        const int next = ::openat(here, name.c_str(), O_DIRECTORY | O_RDONLY | O_CLOEXEC);
        ::close(here);
        here = next;
    }
    ::close(here);
}

} // namespace

TEST_CASE("a folder full of strange things is listed and found without waiting for ever") {
    test::Project project;
    make_things_that_never_end(project.path);
    make_deep_folders(project.path);
    for (const std::string& name : kNames) write_plainly(project.path / name, "price\n");
    project::Index index(project.path.string(), {});
    bool complete = false;
    index.when_complete([&] { complete = true; });
    REQUIRE(test::soon([&] { return complete; }));
    const std::vector<std::string> files = *index.files();
    for (const std::string& name : kNames) CHECK(std::ranges::find(files, project.full(name)) != files.end());
    CHECK(std::ranges::find(files, project.full("inside/plain.txt")) != files.end());
    // Nothing that could be waited for is ever opened to look inside.
    for (const char* name : {"pipe.txt", "socket.txt", "endless.txt", "circle.txt"}) CHECK(std::ranges::find(files, project.full(name)) == files.end());
    std::vector<project::Index::Found> found;
    index.find("txt", 100, [&](std::vector<project::Index::Found> now) { found = std::move(now); });
    CHECK(test::soon([&] { return found.size() == 11; })); // eight of the names, plain, huge and locked
}

TEST_CASE("the tree gives each strange name one row") {
    test::FilesDesk desk;
    make_things_that_never_end(desk.bakery.path);
    make_deep_folders(desk.bakery.path);
    for (const std::string& name : kNames) write_plainly(desk.bakery.path / name, "price\n");
    desk.open();
    if (!desk.stage->works()) return;
    REQUIRE(desk.sees("pipe.txt"));
    CHECK(desk.stage->place_of("line break.txt").h == desk.stage->place_of("pipe.txt").h);
    if (const char* folder = std::getenv("GUOI_PICTURES")) CHECK(desk.stage->save(std::string(folder) + "/strange-tree.png"));
}

TEST_CASE("words are replaced in files with strange names, and nothing else is touched") {
    test::SearchDesk desk;
    fs::remove_all(desk.bakery.path / "shop");
    fs::remove_all(desk.bakery.path / "web");
    make_things_that_never_end(desk.bakery.path);
    for (const std::string& name : kNames) write_plainly(desk.bakery.path / name, "price\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("11 matches in 11 files"));
    if (const char* folder = std::getenv("GUOI_PICTURES")) CHECK(desk.stage->save(std::string(folder) + "/strange-search.png"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    desk.stage->press(keys::kEnter, keys::kCtrl);
    REQUIRE(desk.stage->shows("Replace 11 matches in 11 files?"));
    desk.stage->press(keys::kEnter);
    REQUIRE(desk.sees("Nothing left to replace"));
    for (const std::string& name : kNames) CHECK_MESSAGE(desk.bakery.text(name) == "cost\n", name);
    CHECK(desk.bakery.text("inside/plain.txt") == "cost\n");
    fs::permissions(desk.bakery.path / "locked.txt", fs::perms::owner_read);
    CHECK(desk.bakery.text("locked.txt") == "price\n"); // it could not be read, so it was never in the list
}

TEST_CASE("a file that may only be read is left alone and named") {
    test::SearchDesk desk;
    fs::permissions(desk.bakery.path / "shop/prices.py", fs::perms::owner_read);
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("price");
    REQUIRE(desk.sees("5 matches in 3 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("cost");
    desk.stage->press(keys::kEnter, keys::kCtrl);
    desk.stage->press(keys::kEnter);
    REQUIRE(desk.sees("1 match in 1 file"));
    CHECK(desk.sees("prices.py"));
    CHECK(desk.bakery.text("shop/prices.py") == "PRICE = 3\n");
    CHECK(desk.bakery.text("web/cart.ts") == "const cart = [];\nlet cost = 0;");
    if (const char* folder = std::getenv("GUOI_PICTURES")) CHECK(desk.stage->save(std::string(folder) + "/read-only.png"));
}

TEST_CASE("a file with two names is replaced once, however many files are between them") {
    test::SearchDesk desk;
    fs::remove_all(desk.bakery.path / "shop");
    fs::remove_all(desk.bakery.path / "web");
    fs::create_hard_link(desk.bakery.write("a.txt", "tea\n"), desk.bakery.path / "y.txt");
    write_plainly(desk.bakery.outside / "shared.txt", "tea\n");
    for (const char* name : {"b.txt", "z.txt"}) fs::create_symlink(desk.bakery.outside / "shared.txt", desk.bakery.path / name);
    // More than are worked on at a time: the last ones are read when the first are written.
    for (int i = 0; i < 100; ++i) desk.bakery.write("m" + std::to_string(i) + ".txt", "tea\n");
    desk.open();
    if (!desk.stage->works()) return;
    desk.look_for("tea");
    REQUIRE(desk.sees("104 matches in 104 files"));
    desk.stage->press('H', keys::kCtrl | keys::kShift);
    desk.stage->type("teapot"); // the old word is in the new one, at the same place
    desk.stage->press(keys::kEnter, keys::kCtrl);
    desk.stage->press(keys::kEnter);
    CHECK(desk.sees("Replaced 102 matches in 102 files. 2 files were left alone"));
    for (const char* name : {"a.txt", "b.txt", "m99.txt", "y.txt", "z.txt"}) CHECK_MESSAGE(desk.bakery.text(name) == "teapot\n", name);
    // They were looked at again, and the list says what is in them now.
    REQUIRE(desk.sees("2 matches in 2 files"));
    CHECK(desk.stage->shows("y.txt"));
}
