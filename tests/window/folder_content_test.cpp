#include "window/folder_content.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>

using namespace guoi::window;
using guoi::test::TemporaryFolder;

namespace {

std::vector<std::string> names(const std::vector<FolderEntry>& entries) {
    std::vector<std::string> out;
    for (const FolderEntry& entry : entries) out.push_back(entry.name);
    return out;
}
using Names = std::vector<std::string>;

} // namespace

TEST_CASE("a folder lists folders first and counts like people do") {
    const TemporaryFolder folder;
    for (const char* name : {"part 10/a", "part 2/a", "Album/a", "b.txt", "A.txt", ".git/config"}) folder.write(name, "");
    const FolderContent content = read_folder(folder.path());
    CHECK(names(content.entries) == Names{".git", "Album", "part 2", "part 10", "A.txt", "b.txt"});
    CHECK(content.trouble.empty());
    CHECK(read_folder(folder.path() + "/nothing").trouble == "There is no such folder");
    CHECK(read_folder(folder.path() + "/b.txt").trouble == "This is a file, not a folder");
}

TEST_CASE("a typed path is a folder and the start of a name") {
    CHECK(cut_path("~/Pro", "/home/me") == TypedPath{"/home/me", "Pro"});
    CHECK(cut_path("~", "/home/me") == TypedPath{"/home/me", ""});
    CHECK(cut_path("~/Projects/", "/home/me") == TypedPath{"/home/me/Projects", ""});
    CHECK(cut_path("/etc", "/home/me") == TypedPath{"/", "etc"});
    CHECK(cut_path("/a/b/../", "/home/me") == TypedPath{"/a", ""});
    CHECK(cut_path("Projects/a", "/home/me") == TypedPath{"/home/me/Projects", "a"});
    CHECK(joined("/", "etc") == "/etc");
    CHECK(joined("/a", "b") == "/a/b");
    CHECK(folder_above("/a/b") == "/a");
    CHECK(folder_above("/") == "/");
}

TEST_CASE("a whole path behind the one that stands there already begins anew") {
    CHECK(from_last_beginning("~//etc/hosts") == "/etc/hosts");
    CHECK(from_last_beginning("~/Projects/~/Music") == "~/Music");
    CHECK(from_last_beginning("~/file:///home/me/a.txt") == "/home/me/a.txt");
    CHECK(from_last_beginning("~/Projects/bak") == "~/Projects/bak");
    CHECK(from_last_beginning("") == "");
}

TEST_CASE("an ending of one's own is meant instead of the suggested one, not in front of it") {
    CHECK(has_own_ending("oven.txt", "oven..txt", ".txt")); // the dot of "oven.py" was just typed
    CHECK(has_own_ending("new file.txt", "oven.py.txt", ".txt")); // pasted
    CHECK(has_own_ending("new file.txt", "..txt", ".txt")); // ".env" begins
    CHECK_FALSE(has_own_ending("new file.txt", "oven.txt", ".txt"));
    CHECK_FALSE(has_own_ending("archive.tar.gz", "archive.ta.gz", ".gz")); // the dot stood there before
    CHECK_FALSE(has_own_ending("archive.tar.gz", "archive.v2.tar.gz", ".gz"));
    CHECK_FALSE(has_own_ending("oven.py", "oven.p", ".py")); // the suggestion itself was changed
    CHECK_FALSE(has_own_ending("oven", "oven.", ""));
}

TEST_CASE("typing narrows the list and a dot shows what is hidden") {
    const std::vector<FolderEntry> all = {{".config", true}, {"Bakery", true}, {"my bakery", true}, {"notes.txt", false}};
    CHECK(names(fitting(all, "")) == Names{"Bakery", "my bakery", "notes.txt"});
    CHECK(names(fitting(all, "bak")) == Names{"Bakery", "my bakery"});
    CHECK(names(fitting(all, ".")) == Names{".config", "notes.txt"});
    CHECK(fitting(all, "zzz").empty());
}

TEST_CASE("the folders of earlier projects are places to jump to") {
    const TemporaryFolder folder;
    folder.write("projects/bakery/a", "");
    const auto places = known_places({folder.path() + "/projects/bakery", folder.path() + "/projects/gone"});
    const auto count = std::ranges::count(places, folder.path() + "/projects", &KnownPlace::path);
    CHECK(count == 1);
    CHECK(places.back().path != "");
}
