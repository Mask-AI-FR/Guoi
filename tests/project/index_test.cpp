#include "project/catalog.hpp"
#include "project/index.hpp"
#include "project/news.hpp"
#include "project/rules.hpp"
#include "support.hpp"

#include <sys/resource.h>
#include <unistd.h>

#include <algorithm>
#include <memory>
#include <vector>

using namespace guoi;
using namespace guoi::project;
using guoi::test::Project;
using guoi::test::soon;
namespace fs = std::filesystem;

namespace {

struct Opened {
    std::vector<std::string> told; // everything `changed` ever got
    int anything = 0;              // how often it said "anything may have changed"
    Index index;

    explicit Opened(const Project& project)
        : index(project.path.string(), [this](const std::vector<std::string>& paths) {
              told.insert(told.end(), paths.begin(), paths.end());
              if (paths.empty()) ++anything;
          }) {
        platform::settle();
    }

    // "src/ README.md -old.log": folders with a slash, hidden ones with a minus.
    std::string list(const std::string& path) {
        std::string out;
        static_cast<void>(index.folder(path));
        platform::settle();
        for (const Entry& entry : index.folder(path)) {
            out += (out.empty() ? "" : " ") + std::string(entry.ignored ? "-" : "") + entry.name + (entry.folder ? "/" : "");
        }
        return out;
    }

    // What find() gives, one after the other.
    std::string find(const std::string& typed, int most = 5) {
        std::string out;
        index.find(typed, most, [&out](const std::vector<Index::Found>& found) {
            out.clear();
            for (const auto& one : found) out += (out.empty() ? "" : " ") + one.shown;
        });
        platform::settle();
        return out;
    }

    bool was_told(const std::string& path) const { return std::find(told.begin(), told.end(), path) != told.end(); }
};

} // namespace

TEST_CASE("a folder lists its folders first, then its files, as a person would sort them") {
    const Project project;
    for (const char* name : {"zoo/x", "Apple/x", "file10.txt", "file2.txt", "README.md", "alpha.py", ".env", "école.txt", "old.log"}) {
        project.write(name);
    }
    project.write(".gitignore", "*.log\n");
    Opened opened(project);
    CHECK(opened.list(project.path.string()) == "Apple/ zoo/ .env .gitignore alpha.py école.txt file2.txt file10.txt -old.log README.md");
    CHECK(opened.index.ready(project.path.string()));
    CHECK(opened.was_told(project.path.string()));
}

TEST_CASE("a folder that can not be read says why") {
    const Project project;
    fs::create_directory(project.path / "locked");
    fs::permissions(project.path / "locked", fs::perms::none);
    Opened opened(project);
    CHECK(opened.list(project.full("locked")).empty());
    CHECK(opened.index.trouble(project.full("locked")) == "You are not allowed to look into this folder");
    CHECK(opened.list(project.full("nowhere")).empty());
    CHECK(opened.index.trouble(project.full("nowhere")) == "This folder no longer exists");
    fs::permissions(project.path / "locked", fs::perms::owner_all);
}

TEST_CASE("a link that leads back is shown but not followed") {
    const Project project;
    project.write("a/b/deep.txt");
    fs::create_directory_symlink(project.path, project.path / "a/b/top");
    fs::create_symlink("nowhere", project.path / "broken");
    REQUIRE(platform::write_file(project.outside / "shared/other.txt", "x"));
    fs::create_directory_symlink(project.outside / "shared", project.path / "shared");
    Opened opened(project);
    CHECK(opened.list(project.full("a/b")) == "top/ deep.txt");
    CHECK(opened.list(project.full("a/b/top")).empty());
    CHECK(opened.index.trouble(project.full("a/b/top")) == "This link leads back to a folder above it");
    // A folder from somewhere else belongs to the project, once.
    CHECK(opened.find("txt") == "a/b/deep.txt shared/other.txt");
    CHECK(*opened.index.files() == std::vector<std::string>{project.full("a/b/deep.txt"), project.full("shared/other.txt")});
}

TEST_CASE("a link to what never ends is not followed") {
    const Project project;
    project.write("a.txt");
    // A small part of it. /proc itself would be a million files.
    fs::create_directory_symlink("/proc/sys/kernel/random", project.path / "here");
    Opened opened(project);
    CHECK(*opened.index.files() == std::vector<std::string>{project.full("a.txt")});
    // Who opens it by hand sees what is in it.
    CHECK_FALSE(opened.list(project.full("here")).empty());
}

TEST_CASE("files that come, change, move and go are noticed") {
    const Project project;
    project.write("src/one.py");
    project.write("src/two.py");
    Opened opened(project);
    REQUIRE(opened.list(project.full("src")) == "one.py two.py");
    SUBCASE("a new file") {
        project.write("src/three.py");
        CHECK(soon([&] { return opened.list(project.full("src")) == "one.py three.py two.py"; }));
        CHECK(opened.find("three") == "src/three.py");
        CHECK(opened.was_told(project.full("src/three.py")));
    }
    SUBCASE("a file with new content") {
        opened.told.clear();
        const std::uint64_t before = opened.index.version();
        project.write("src/one.py", "changed\n");
        CHECK(soon([&] { return opened.was_told(project.full("src/one.py")); }));
        CHECK(opened.index.version() == before); // the tree has nothing to draw again
    }
    SUBCASE("a new name") {
        fs::rename(project.path / "src/one.py", project.path / "src/uno.py");
        CHECK(soon([&] { return opened.find("uno") == "src/uno.py"; }));
        CHECK(opened.find("one").empty());
        CHECK(opened.list(project.full("src")) == "two.py uno.py");
    }
    SUBCASE("a deleted file") {
        fs::remove(project.path / "src/one.py");
        CHECK(soon([&] { return opened.find("one").empty(); }));
        CHECK(opened.list(project.full("src")) == "two.py");
    }
    SUBCASE("a folder with everything in it") {
        REQUIRE(platform::write_file(project.outside / "ready/deep/new.py", "x"));
        fs::rename(project.outside / "ready", project.path / "src/ready");
        CHECK(soon([&] { return opened.find("new") == "src/ready/deep/new.py"; }));
        fs::rename(project.path / "src", project.path / "lib");
        CHECK(soon([&] { return opened.find("py", 9) == "lib/one.py lib/two.py lib/ready/deep/new.py"; }));
        project.write("lib/ready/deep/later.py");
        CHECK(soon([&] { return opened.find("later") == "lib/ready/deep/later.py"; }));
        fs::remove_all(project.path / "lib");
        CHECK(soon([&] { return opened.find("py").empty() && opened.index.files()->empty(); }));
    }
    SUBCASE("a folder that is deleted and made again") {
        fs::remove_all(project.path / "src");
        project.write("src/other.py");
        CHECK(soon([&] { return opened.list(project.full("src")) == "other.py"; }));
        CHECK(soon([&] { return opened.find("py") == "src/other.py"; })); // not from the same reading as the list
        project.write("src/more.py");
        CHECK(soon([&] { return opened.list(project.full("src")) == "more.py other.py"; }));
    }
}

TEST_CASE("news of a folder that is still read for the first time is not lost") {
    const Project project;
    project.write("src/one.py");
    const std::string root = project.path.string();
    const RulesPtr rules = Rules::above(root, {});
    Catalog catalog(root);
    catalog.put(root, read_folder(root, rules), 1);
    const auto scan = std::make_shared<Scan>(root, [](const std::string&, const RulesPtr&) { return Listing{}; });
    Watcher watcher([](const Watcher::News&) {});
    Reader slow{root, catalog, *scan, watcher}, quick{root, catalog, *scan, watcher};
    quick.read = [&rules](const std::string& folder) { return Fresh{folder, read_folder(folder, rules), 3}; };
    // One helper reads the new folder. Before it is done a file comes, and another
    // helper hears of it.
    slow.read = [&](const std::string& folder) {
        Fresh old{folder, read_folder(folder, rules), 2};
        static_cast<void>(quick.take_in({.moved = {project.write("src/two.py")}}));
        return old;
    };
    static_cast<void>(slow.read_for_scan(project.full("src")));
    CHECK(all_files(*catalog.now(), root) == std::vector<std::string>{project.full("src/one.py"), project.full("src/two.py")});
}

TEST_CASE("a changed .gitignore counts at once") {
    const Project project;
    project.write("made/a.js");
    project.write("src/b.js");
    project.write(".gitignore", "*.log\n");
    Opened opened(project);
    CHECK(opened.find("js") == "src/b.js made/a.js");
    REQUIRE(opened.list(project.full("made")) == "a.js");
    project.write(".gitignore", "made/\n");
    CHECK(soon([&] { return opened.find("js") == "src/b.js"; }));
    CHECK(soon([&] { return opened.list(project.full("made")) == "-a.js"; }));
    CHECK(opened.list(project.path.string()) == "-made/ src/ .gitignore");
    project.write(".gitignore", "");
    CHECK(soon([&] { return opened.find("js") == "src/b.js made/a.js"; }));
    CHECK(soon([&] { return opened.list(project.full("made")) == "a.js"; }));
}

TEST_CASE("many changes at once become one call") {
    const Project project;
    project.write("first");
    Opened opened(project);
    REQUIRE(opened.list(project.path.string()) == "first");
    opened.told.clear();
    int calls = 0;
    Index other(project.path.string(), [&calls](const auto&) { ++calls; });
    platform::settle();
    calls = 0;
    for (int i = 0; i < 300; ++i) project.write("many/" + std::to_string(i));
    CHECK(soon([&] { return other.files()->size() == 301; }));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    platform::settle();
    CHECK(calls <= 4);
}

TEST_CASE("what the app itself did shows without waiting") {
    const Project project;
    project.write("a.txt");
    Opened opened(project);
    project.write("b.txt");
    opened.index.touched({project.full("b.txt")});
    platform::settle();
    CHECK(opened.find("b.t") == "b.txt");
}

TEST_CASE("a commit in the terminal is noticed") {
    const Project project;
    fs::create_directories(project.path / ".git/info");
    project.write(".git/HEAD", "ref: refs/heads/main\n");
    Opened opened(project);
    CHECK(opened.list(project.path.string()).empty());
    project.write(".git/HEAD", "ref: refs/heads/other\n");
    CHECK(soon([&] { return opened.was_told(project.full(".git/HEAD")); }));
}

TEST_CASE("the open folder itself is deleted") {
    const Project project;
    project.write("a.txt");
    Opened opened(project);
    REQUIRE(opened.list(project.path.string()) == "a.txt");
    fs::remove_all(project.path);
    CHECK(soon([&] { return opened.index.trouble(project.path.string()) == "This folder no longer exists"; }));
    CHECK(opened.find("a").empty());
}

TEST_CASE("when the system allows no watching, coming back to the window shows what changed") {
    const Project project;
    project.write("a.txt");
    // As if every number for an open file was taken: the watcher gets none.
    const int next = ::dup(STDERR_FILENO);
    REQUIRE(next >= 0);
    ::close(next);
    rlimit before{};
    REQUIRE(::getrlimit(RLIMIT_NOFILE, &before) == 0);
    rlimit none = before;
    none.rlim_cur = static_cast<rlim_t>(next);
    REQUIRE(::setrlimit(RLIMIT_NOFILE, &none) == 0);
    Opened opened(project);
    REQUIRE(::setrlimit(RLIMIT_NOFILE, &before) == 0);

    opened.index.refresh();
    REQUIRE(soon([&] { return opened.list(project.path.string()) == "a.txt"; }));
    project.write("deep/b.txt");
    std::this_thread::sleep_for(std::chrono::milliseconds(150)); // it would have been told by now
    CHECK(opened.list(project.path.string()) == "a.txt");
    opened.index.refresh();
    CHECK(soon([&] { return opened.list(project.path.string()) == "deep/ a.txt"; }));
    CHECK(soon([&] { return opened.find("b") == "deep/b.txt"; }));
}
