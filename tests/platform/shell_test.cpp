#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/shell.hpp"

#include <doctest/doctest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

#include <unistd.h>

using namespace guoi;

namespace {

// A folder with a shell of its own, so the real one is never asked.
class OwnShell {
public:
    explicit OwnShell(const std::string& says) : m_before(value_of("SHELL")) {
        m_folder = std::filesystem::temp_directory_path() / ("guoi-shell-" + std::to_string(::getpid()));
        std::filesystem::create_directories(m_folder);
        program("shell", says);
        ::setenv("SHELL", (m_folder / "shell").c_str(), 1);
    }
    ~OwnShell() {
        platform::set_program_folders({});
        ::setenv("SHELL", m_before.c_str(), 1);
        std::filesystem::remove_all(m_folder);
    }
    OwnShell(const OwnShell&) = delete;
    OwnShell& operator=(const OwnShell&) = delete;

    void program(const std::string& name, const std::string& body) const {
        std::ofstream(m_folder / name) << "#!/bin/sh\n" << body << "\n";
        std::filesystem::permissions(m_folder / name, std::filesystem::perms::owner_all);
    }
    [[nodiscard]] std::string folder() const { return m_folder.string(); }

private:
    static std::string value_of(const char* name) {
        const char* value = std::getenv(name);
        return value ? value : "";
    }
    std::filesystem::path m_folder;
    std::string m_before;
};

} // namespace

TEST_CASE("the shell is asked like one in a terminal, and its greeting does not disturb") {
    const OwnShell shell(R"(echo "Welcome back. /usr/bin is full of programs."
[ "$1 $2 $3" = "-l -i -c" ] || exit 1
PATH="/home/me/.tools/bin:$PATH" exec sh -c "$4")");
    const auto found = platform::ask_shell_for_folders();
    REQUIRE(found);
    CHECK(found->starts_with("/home/me/.tools/bin:"));
    CHECK(found->find('\n') == std::string::npos);
}

TEST_CASE("a shell without a useful answer changes nothing") {
    for (const char* says : {"exit 1", "echo hello", "echo GUOI-PROGRAM-FOLDERS", "echo GUOI-PROGRAM-FOLDERS; echo 'no folders'"}) {
        const OwnShell shell(says);
        CHECK_FALSE(platform::ask_shell_for_folders());
    }
}

TEST_CASE("programs are found in the folders the shell knows, and so is what they start") {
    const OwnShell shell("exit 0");
    shell.program("guoi-tool", "echo from the tool");
    shell.program("guoi-starter", "guoi-tool");
    CHECK(platform::find_program("guoi-tool").empty());
    platform::set_program_folders(shell.folder() + ":" + platform::program_folders());
    CHECK(platform::find_program("guoi-tool") == shell.folder() + "/guoi-tool");
    CHECK(platform::run({.words = {"guoi-starter"}}).output == "from the tool\n");
    // What somebody asks for by name still counts more.
    CHECK(platform::run({.words = {"/bin/sh", "-c", "echo $PATH"}, .environment = {{"PATH", "/only/this"}}}).output == "/only/this\n");
}

TEST_CASE("a program we start never looks for others in the folder it works in") {
    // That is what an empty or relative part of PATH means, and the folder may be the project of a stranger.
    const OwnShell shell("exit 0");
    const platform::Command question{.words = {"/bin/sh", "-c", "echo $PATH"}};
    platform::set_program_folders(":node_modules/.bin:/usr/bin:.::/bin:");
    CHECK(platform::run(question).output == "/usr/bin:/bin\n");
    platform::set_program_folders("node_modules/.bin");
    CHECK(platform::run(question).output == "/usr/local/bin:/usr/bin:/bin\n");
}

TEST_CASE("the shell is asked at home, not in the project that Guoi was started in") {
    const OwnShell shell("echo GUOI-PROGRAM-FOLDERS; pwd");
    const char* home = std::getenv("HOME");
    const std::string before = home ? home : "/";
    ::setenv("HOME", shell.folder().c_str(), 1);
    const auto found = platform::ask_shell_for_folders();
    ::setenv("HOME", before.c_str(), 1);
    REQUIRE(found);
    CHECK(std::filesystem::equivalent(*found, shell.folder()));
}

TEST_CASE("without a shell of one's own there is still one") {
    const OwnShell shell("exit 0");
    CHECK(platform::users_shell().name == "shell");
    ::setenv("SHELL", "/usr/bin/false", 1);
    CHECK(platform::users_shell().name != "false");
    ::setenv("SHELL", "not/a/full/path", 1);
    CHECK(platform::users_shell().path.starts_with('/'));
}
