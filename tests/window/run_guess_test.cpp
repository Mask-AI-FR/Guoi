#include "window/run_guess.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

using guoi::test::TemporaryFolder;
using guoi::window::guess_run;
using guoi::window::shell_word;

namespace {

std::string best(const TemporaryFolder& folder, const std::string& file = {}) {
    const auto all = guess_run(folder.path(), file.empty() ? file : folder.path() + "/" + file, "/build");
    return all.empty() ? "" : all.front().command;
}

} // namespace

TEST_CASE("each kind of project is started its own way") {
    const TemporaryFolder folder;
    SUBCASE("npm") {
        folder.write("package.json", R"({"scripts": {"start": "node .", "dev": "vite"}})");
        CHECK(best(folder) == "npm run dev");
    }
    SUBCASE("pnpm without dev") {
        folder.write("package.json", R"({"scripts": {"start": "node .", "build": "tsc"}})");
        folder.write("pnpm-lock.yaml", "");
        CHECK(best(folder) == "pnpm run start");
    }
    SUBCASE("a program in Rust") {
        folder.write("Cargo.toml", "[package]\nname = \"a\"\n");
        folder.write("src/main.rs", "fn main() {}\n");
        CHECK(best(folder) == "cargo run");
    }
    SUBCASE("a library in Rust") {
        folder.write("Cargo.toml", "[package]\nname = \"a\"\n");
        folder.write("src/lib.rs", "");
        CHECK(best(folder) == "cargo test");
    }
    SUBCASE("Go") {
        folder.write("go.mod", "module a\n");
        folder.write("main.go", "package main\n");
        CHECK(best(folder) == "go run .");
    }
    SUBCASE("Go with programs in cmd") {
        folder.write("go.mod", "module a\n");
        folder.write("cmd/server/main.go", "package main\n");
        CHECK(best(folder) == "go run ./cmd/server");
    }
    SUBCASE("make with a target") {
        folder.write("Makefile", "build:\n\tcc a.c\nrun: build\n\t./a\n");
        CHECK(best(folder) == "make run");
    }
    SUBCASE("make without one") {
        folder.write("Makefile", "run := 1\nall:\n\tcc a.c\n");
        CHECK(best(folder) == "make");
    }
    SUBCASE("CMake") {
        folder.write("CMakeLists.txt", "project(a)\n");
        CHECK(best(folder) == "cmake -B build && cmake --build build");
    }
    SUBCASE("Python") {
        folder.write("pyproject.toml", "[project]\nname = \"a\"\n");
        folder.write("main.py", "print(1)\n");
        CHECK(best(folder) == "python3 main.py");
    }
    SUBCASE("Python with its own environment") {
        folder.write("main.py", "print(1)\n");
        folder.write(".venv/bin/python", "");
        CHECK(best(folder) == ".venv/bin/python main.py");
    }
    SUBCASE("Django") {
        folder.write("manage.py", "");
        folder.write("app.py", "");
        CHECK(best(folder) == "python3 manage.py runserver");
    }
    SUBCASE("compose") {
        folder.write("docker-compose.yml", "services: {}\n");
        CHECK(best(folder) == "docker compose up");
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
    CHECK(best(folder).empty());
}
