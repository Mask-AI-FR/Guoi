#include "window/run_guess.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

using guoi::test::TemporaryFolder;
using guoi::window::guess_run;
using guoi::window::shell_word;

namespace {

std::string best(const TemporaryFolder& folder, const std::string& file = {}) {
    const auto all = guess_run(folder.path(), file.empty() ? file : folder.path() + "/" + file, "/build");
    return all.empty() ? "" : all.front().command;
}

struct Project {
    std::string what;
    std::vector<std::pair<std::string, std::string>> files; // name and words
    std::string command;
};

const std::vector<Project> kProjects = {
    {"npm", {{"package.json", R"({"scripts": {"start": "node .", "dev": "vite"}})"}}, "npm run dev"},
    {"pnpm without dev", {{"package.json", R"({"scripts": {"start": "node .", "build": "tsc"}})"}, {"pnpm-lock.yaml", ""}}, "pnpm run start"},
    {"a program in Rust", {{"Cargo.toml", "[package]\nname = \"a\"\n"}, {"src/main.rs", "fn main() {}\n"}}, "cargo run"},
    {"a library in Rust", {{"Cargo.toml", "[package]\nname = \"a\"\n"}, {"src/lib.rs", ""}}, "cargo test"},
    {"Go", {{"go.mod", "module a\n"}, {"main.go", "package main\n"}}, "go run ."},
    {"Go with programs in cmd", {{"go.mod", "module a\n"}, {"cmd/server/main.go", "package main\n"}}, "go run ./cmd/server"},
    {"make with a target", {{"Makefile", "build:\n\tcc a.c\nrun: build\n\t./a\n"}}, "make run"},
    {"make without one", {{"Makefile", "run := 1\nall:\n\tcc a.c\n"}}, "make"},
    {"CMake", {{"CMakeLists.txt", "project(a)\n"}}, "cmake -B build && cmake --build build"},
    {"Python", {{"pyproject.toml", "[project]\nname = \"a\"\n"}, {"main.py", "print(1)\n"}}, "python3 main.py"},
    {"Python with its own environment", {{"main.py", "print(1)\n"}, {".venv/bin/python", ""}}, ".venv/bin/python main.py"},
    {"Python with a command of its own and uv", {{"pyproject.toml", "[project]\nname = \"shop\"\n\n[project.scripts]\nshop = \"shop.main:run\"\n"}, {"uv.lock", ""}, {"main.py", ""}}, "uv run shop"},
    {"Python with a command of its own and Poetry", {{"pyproject.toml", "[tool.poetry.scripts]\n  \"shop-web\" = \"shop.web:run\"\n"}, {"poetry.lock", ""}}, "poetry run shop-web"},
    {"Python with a command that is installed", {{"pyproject.toml", "[project.scripts]\nshop = \"shop.main:run\"\n"}, {".venv/bin/python", ""}, {".venv/bin/shop", ""}}, ".venv/bin/shop"},
    {"Python with a command that is not installed", {{"pyproject.toml", "[project.scripts]\nshop = \"shop.main:run\"\n"}, {"app.py", ""}}, "python3 app.py"},
    {"Django", {{"manage.py", ""}, {"app.py", ""}}, "python3 manage.py runserver"},
    {"compose", {{"docker-compose.yml", "services: {}\n"}}, "docker compose up"}};

} // namespace

TEST_CASE("each kind of project is started its own way") {
    for (const Project& project : kProjects) {
        CAPTURE(project.what);
        const TemporaryFolder folder;
        for (const auto& [name, words] : project.files) folder.write(name, words);
        CHECK(best(folder) == project.command);
    }
}

TEST_CASE("without a project the file on screen is started") {
    const TemporaryFolder folder;
    CHECK(best(folder, "tools/hello.py") == "python3 tools/hello.py");
    CHECK(best(folder, "a.go") == "go run a.go");
    CHECK(best(folder, "my script.sh") == "bash 'my script.sh'");
    CHECK(best(folder, "hello.c") == "gcc hello.c -o /build/hello && /build/hello");
    CHECK(best(folder, "-c.py") == "python3 ./-c.py");
    CHECK(best(folder, "notes.txt").empty());
    CHECK(best(folder).empty());
}

TEST_CASE("the project comes first and the file on screen stays a choice") {
    const TemporaryFolder folder;
    folder.write("package.json", R"({"scripts": {"dev": "vite"}})");
    const auto all = guess_run(folder.path(), folder.path() + "/seed.py", "/build");
    REQUIRE(all.size() == 2);
    CHECK_FALSE(all[0].open_file);
    CHECK(all[1].open_file);
    CHECK(all[1].command == "python3 seed.py");
}

TEST_CASE("names from a project cannot become commands") {
    CHECK(shell_word("a.py") == "a.py");
    CHECK(shell_word("a; rm -rf b.py") == "'a; rm -rf b.py'");
    CHECK(shell_word("it's $(x)") == "'it'\\''s $(x)'");
    const TemporaryFolder folder;
    folder.write("package.json", "{ this is no json");
    folder.write("uv.lock", "");
    folder.write("pyproject.toml", "[project.scripts]\n\"a; rm -rf b\" = \"a:b\"\n--help = \"a:b\"\n = \"a:b\"\n[other]\nno_command = 1\n");
    CHECK(best(folder).empty());
}
