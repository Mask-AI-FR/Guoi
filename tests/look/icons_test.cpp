#include "look/file_icons.hpp"
#include "look/icons.hpp"
#include "look/line_icons.hpp"

#include <doctest/doctest.h>

#include <algorithm>

using guoi::look::file_icon_name;
using guoi::look::Shade;

TEST_CASE("the exact name of a file counts before its ending") {
    CHECK(file_icon_name("package.json", Shade::dark) == "nodejs");
    CHECK(file_icon_name("data.json", Shade::dark) == "json");
    CHECK(file_icon_name("README.md", Shade::dark) == "readme");
    CHECK(file_icon_name("notes.md", Shade::dark) == "markdown");
    CHECK(file_icon_name("Dockerfile", Shade::dark) == "docker");
    CHECK(file_icon_name("CMakeLists.txt", Shade::dark) == "cmake");
}

TEST_CASE("the longest ending counts first") {
    CHECK(file_icon_name("cart.test.ts", Shade::dark) == "test-ts");
    CHECK(file_icon_name("types.d.ts", Shade::dark) == "typescript-def");
    CHECK(file_icon_name("cart.ts", Shade::dark) == "typescript");
    CHECK(file_icon_name("a.b.c.d.py", Shade::dark) == "python");
}

TEST_CASE("files that start with a dot have icons too") {
    CHECK(file_icon_name(".gitignore", Shade::dark) == "git");
    CHECK(file_icon_name(".env", Shade::dark) == "tune");
    CHECK(file_icon_name(".hidden", Shade::dark) == "file");
}

TEST_CASE("big and small letters make no difference, and a whole path works") {
    CHECK(file_icon_name("MAIN.PY", Shade::dark) == "python");
    CHECK(file_icon_name("/home/somebody/bakery/shop/orders.py", Shade::dark) == "python");
    CHECK(file_icon_name("shop.py/notes", Shade::dark) == "file");
}

TEST_CASE("strange names give the plain file icon") {
    for (const char* name : {"", ".", "..", "...", "a.", "/", "no-ending", "x.\xff\xfe", "ending.nobodyknows"}) {
        CAPTURE(name);
        CHECK(file_icon_name(name, Shade::dark) == "file");
    }
}

TEST_CASE("the light theme uses the drawings made for light backgrounds") {
    CHECK(file_icon_name("pyproject.toml", Shade::light) == "python-misc");
    CHECK(file_icon_name("settings.toml", Shade::light) == "toml_light");
    CHECK(file_icon_name("settings.toml", Shade::dark) == "toml");
    CHECK(file_icon_name("next.config.js", Shade::light) == "next_light");
}

TEST_CASE("every drawing is on disk, also the ones made out of another one") {
    CHECK(guoi::look::file_icon_svg("python"));
    CHECK(guoi::look::file_icon_svg("latex"));
    CHECK(guoi::look::file_icon_svg("file"));
    CHECK_FALSE(guoi::look::file_icon_svg("no such drawing"));
}

TEST_CASE("the line icons of the drawing are there") {
    for (const char* name : {"ChevronDown", "FolderOpen", "Folder", "Search", "BranchCompare", "AlertTriangle", "Play",
                             "Subtract", "Square", "Cancel", "Add", "BranchFork2"}) {
        CAPTURE(name);
        CHECK_FALSE(guoi::look::line_icon_shapes(name).empty());
    }
    CHECK(guoi::look::line_icon_shapes("Nothing").empty());
    CHECK(guoi::look::line_icon_shapes("").empty());
}

TEST_CASE("the small logo fills more of its tile than the big one") {
    CHECK(guoi::look::logo_svg(24).find("scale(0.9)") != std::string::npos);
    CHECK(guoi::look::logo_svg(48).find("scale(0.8)") != std::string::npos);
}
