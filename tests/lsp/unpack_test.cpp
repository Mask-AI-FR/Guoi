#include "lsp/installer.hpp"
#include "lsp/own_folder.hpp"
#include "lsp/project_folder.hpp"
#include "lsp/recipe.hpp"
#include "lsp/unpack.hpp"
#include "platform/process.hpp"

#include <doctest/doctest.h>

#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

using namespace guoi;
using namespace guoi::lsp;
namespace fs = std::filesystem;

namespace {

struct Folder {
    fs::path path = fs::temp_directory_path() / ("guoi-unpack-" + std::to_string(::getpid()));
    Folder() { fs::create_directories(path); }
    ~Folder() { fs::remove_all(path); }
    Folder(const Folder&) = delete;
    Folder& operator=(const Folder&) = delete;
    void write(const std::string& name, const std::string& text) const {
        fs::create_directories((path / name).parent_path());
        std::ofstream(path / name) << text;
    }
    void run(std::vector<std::string> words) const {
        platform::Command command;
        command.words = std::move(words);
        command.folder = path.string();
        REQUIRE(platform::run(command).code == 0);
    }
};

const char* kList = R"j({"servers":[
    {"id":"good","name":"Good","languages":["python"],"own":["node","{home}/run.js"],"options":{"lib":"{home}/lib","list":["{home}"]},
     "install":{"version":"1.2.3","from":"example.org","needs":["node"],"downloads":[
        {"url":"https://example.org/a.tgz","sha256":"0123456789012345678901234567890123456789012345678901234567890123","bytes":3000000,"pack":"tar","into":"node_modules/a","strip":1}]}},
    {"id":"path","name":"Only in PATH","languages":["go","go.mod"],"program":["sh","-c"],"elsewhere":"It comes with Go."},
    {"id":"../evil","name":"Bad name","languages":["c"],"program":["sh"]},
    {"id":"http","name":"Not safe","languages":["c"],"own":["{home}/x"],"install":{"downloads":[
        {"url":"http://example.org/a","sha256":"0123456789012345678901234567890123456789012345678901234567890123","bytes":3,"pack":"none","into":"x"}]}},
    {"id":"outside","name":"Leaves its folder","languages":["c"],"own":["{home}/x"],"install":{"downloads":[
        {"url":"https://example.org/a","sha256":"0123456789012345678901234567890123456789012345678901234567890123","bytes":3,"pack":"none","into":"../../x"}]}},
    {"id":"nothing","name":"No way to get it","languages":["c"]},
    7]})j";

} // namespace

TEST_CASE("a list of servers is read, entries that are not safe are left out") {
    const Folder folder;
    folder.write("servers.json", kList);
    const auto all = read_recipes(folder.path / "servers.json");
    REQUIRE(all.size() == 2);
    CHECK(all[0].can_install());
    CHECK(all[0].download_size() == 3000000);
    CHECK(all[1].elsewhere == "It comes with Go.");
    syntax::Language language;
    language.id = "go.mod";
    CHECK(recipe_for(all, language) == &all[1]);
    language.id = "cobol";
    CHECK(recipe_for(all, language) == nullptr);
    CHECK(read_recipes(folder.path / "missing.json").empty());
}

TEST_CASE("the folder of a server is filled into its settings") {
    const auto value = json::parse(R"({"lib":"{home}/lib","list":["{home}",3],"deep":{"a":"x{home}y{home}"}})");
    CHECK(json::dump(with_home(*value, "/s")) == R"({"lib":"/s/lib","list":["/s",3],"deep":{"a":"x/sy/s"}})");
}

TEST_CASE("a program inside the opened project is never started") {
    const Folder folder;
    folder.write("project/bin/helper", "#!/bin/sh\n");
    fs::permissions(folder.path / "project/bin/helper", fs::perms::owner_all);
    const std::string old_path = std::getenv("PATH");
    ::setenv("PATH", ((folder.path / "project/bin").string() + ":" + old_path).c_str(), 1);
    Recipe recipe;
    recipe.id = "helper";
    recipe.program = {"helper", "--stdio"};
    CHECK_FALSE(find_server(recipe, folder.path / "project").has_value());
    const auto elsewhere = find_server(recipe, folder.path / "other");
    REQUIRE(elsewhere.has_value());
    CHECK(elsewhere->words == std::vector<std::string>{(folder.path / "project/bin/helper").string(), "--stdio"});
    ::setenv("PATH", old_path.c_str(), 1);
}

TEST_CASE("archives are opened into their folder without their outer one") {
    const Folder folder;
    folder.write("made/package/a.txt", "a");
    folder.write("made/package/lib/b.txt", "b");
    folder.run({"tar", "-czf", "a.tgz", "-C", "made", "package"});
    Download download;
    download.pack = Download::Pack::tar;
    download.strip = 1;
    CHECK(unpack(folder.path / "a.tgz", download, folder.path / "out/x"));
    CHECK(fs::exists(folder.path / "out/x/a.txt"));
    CHECK(fs::exists(folder.path / "out/x/lib/b.txt"));
    CHECK(stays_in_place(folder.path / "out"));

    folder.write("tool", "#!/bin/sh\n");
    folder.run({"gzip", "-k", "tool"});
    fs::rename(folder.path / "tool.gz", folder.path / "file0");
    download.pack = Download::Pack::gzip;
    CHECK(unpack(folder.path / "file0", download, folder.path / "out/bin/tool"));
    CHECK(::access((folder.path / "out/bin/tool").c_str(), X_OK) == 0);
}

TEST_CASE("half of a zip archive does not count as all of it, and a link in one moves nobody's files") {
    if (platform::find_program("zip").empty() || platform::find_program("unzip").empty()) return;
    const Folder folder;
    for (int i = 0; i < 20; ++i) folder.write("tool/" + std::to_string(i), "x");
    folder.write("tool/lib/new", "x");
    folder.run({"zip", "-qr", "whole.zip", "tool"});
    folder.run({"cp", "whole.zip", "again.zip"});
    Download download;
    download.pack = Download::Pack::zip;
    download.strip = 1;
    CHECK(unpack(folder.path / "whole.zip", download, folder.path / "out/x"));
    CHECK(fs::exists(folder.path / "out/x/19"));
    CHECK(fs::exists(folder.path / "out/x/lib/new"));
    folder.write("out/y/lib/old", "x"); // in the way of one of the 21 parts
    CHECK_FALSE(unpack(folder.path / "again.zip", download, folder.path / "out/y"));

    folder.write("mine/letter.txt", "x");
    fs::create_directory_symlink(folder.path / "mine", folder.path / "link");
    folder.run({"zip", "-qy", "link.zip", "link"});
    CHECK_FALSE(unpack(folder.path / "link.zip", download, folder.path / "out/z"));
    CHECK(fs::exists(folder.path / "mine/letter.txt"));
}

TEST_CASE("an archive that wants to write elsewhere is not opened") {
    const Folder folder;
    folder.write("made/a.txt", "a");
    folder.run({"tar", "-cPf", "up.tar", "--transform", "s,made/a.txt,../../outside.txt,", "made/a.txt"});
    Download download;
    download.pack = Download::Pack::tar;
    CHECK_FALSE(unpack(folder.path / "up.tar", download, folder.path / "out/x"));
    CHECK_FALSE(fs::exists(folder.path / "outside.txt"));
    CHECK_FALSE(are_safe_names("a/b\n/etc/passwd\n"));
    CHECK_FALSE(are_safe_names("a/../../b\n"));
    CHECK(are_safe_names("a/b\na..b/c\n"));
    folder.write("broken.tar", "this is no archive");
    CHECK_FALSE(unpack(folder.path / "broken.tar", download, folder.path / "out/y"));
}

TEST_CASE("a download that does not end is stopped at the size it should have") {
    const Folder folder;
    // Somebody sends for ever. The real curl gives up with 63 when it was told a
    // size; without one the line breaks some day, and the disk is full by then.
    folder.write("bin/curl", "#!/bin/sh\ncase \" $* \" in *' --max-filesize 3000000 '*) exit 63 ;; esac\nexit 56\n");
    fs::permissions(folder.path / "bin/curl", fs::perms::owner_all);
    const test::Variable programs{"PATH", (folder.path / "bin").string() + ":" + std::getenv("PATH")};
    folder.write("servers.json", kList);
    const auto done = install(read_recipes(folder.path / "servers.json").front(), folder.path / "servers/good-1.2.3", {}, [](const std::string&) {});
    REQUIRE_FALSE(done);
    CHECK(done.reason() == "What arrived is not the file Guoi expects, so it was thrown away.");
    CHECK(fs::is_empty(folder.path / "servers"));
}

TEST_CASE("a link that points out of the folder is noticed") {
    const Folder folder;
    folder.write("tree/a.txt", "a");
    fs::create_symlink("a.txt", folder.path / "tree/inside");
    CHECK(stays_in_place(folder.path / "tree"));
    fs::create_symlink("/etc", folder.path / "tree/outside");
    CHECK_FALSE(stays_in_place(folder.path / "tree"));
    CHECK_FALSE(stays_in_place(folder.path / "missing"));
}

TEST_CASE("the project of a file begins at the outermost mark, and never at the home folder") {
    const Folder folder;
    folder.write("root/go/go.mod", "");
    folder.write("root/go/deep/go.mod", "");
    folder.write("root/net/app.sln", "");
    const std::vector<std::string> marks = {"go.mod", "*.sln"};
    const fs::path root = folder.path / "root";
    CHECK(project_folder(root, root / "go/deep/a.go", marks) == (root / "go").string());
    CHECK(project_folder(root, root / "net/src/a.cs", marks) == (root / "net").string());
    CHECK(project_folder(root, root / "other/a.go", marks) == root.string());
    CHECK(project_folder(root, "/usr/lib/go/a.go", marks) == root.string());
    const fs::path home = std::getenv("HOME");
    CHECK(project_folder(home, home / "a.go", {"no such mark"}).empty());
    CHECK(project_folder("/", "/etc/a.go", {"no such mark"}).empty());
}

TEST_CASE("the packages for a Python file are found next to it or further up, without running anything") {
    const Folder folder;
    const fs::path root = folder.path / "open";
    const auto put = [](const fs::path& venv) {
        fs::create_directories(venv / "lib/python3.12/site-packages");
        return std::vector<std::string>{(venv / "lib/python3.12/site-packages").string()};
    };
    put(folder.path / ".venv"); // outside of what is open
    CHECK(python_packages(root, root / "api/app/main.py").folders.empty());
    const auto of_all = put(root / ".venv");
    const auto of_shop = put(root / "shop/venv");
    CHECK(python_packages(root, root / "api/app/main.py").folders == of_all);
    CHECK(python_packages(root, root / "api/app/main.py").owner == root.string());
    CHECK(python_packages(root, root / "shop/app/main.py").folders == of_shop); // the nearest ones
    CHECK(python_packages(root, root / "shop/app/main.py").owner == (root / "shop").string());
    CHECK(python_packages(root, "/usr/lib/python3/this.py").folders.empty());
    CHECK(python_packages("", root / "api/app/main.py").folders.empty());
}

TEST_CASE("sizes are said the way people say them") {
    CHECK(shown_size(34400000) == "34 MB");
    CHECK(shown_size(900000) == "900 KB");
    CHECK(shown_size(5) == "1 KB");
}
