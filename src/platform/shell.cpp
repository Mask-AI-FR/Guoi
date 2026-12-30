#include "platform/shell.hpp"

#include "platform/files.hpp"
#include "platform/process.hpp"

#include <pwd.h>
#include <unistd.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <mutex>
#include <string_view>

namespace guoi::platform {

namespace {

constexpr double kPatience = 5;
// The files of the user may write something themselves: a greeting, a hint.
constexpr std::string_view kMark = "GUOI-PROGRAM-FOLDERS";

struct Folders {
    std::mutex mutex;
    std::string known; // empty: PATH
};

Folders& folders() {
    static Folders value;
    return value;
}

bool can_start(const std::string& path) {
    const std::string name = std::filesystem::path(path).filename();
    // The two that keep people from signing in.
    return path.starts_with('/') && name != "nologin" && name != "false" && ::access(path.c_str(), X_OK) == 0;
}

std::string shell_of_account() {
    passwd user{};
    passwd* found = nullptr;
    std::array<char, 4096> words;
    ::getpwuid_r(::getuid(), &user, words.data(), words.size(), &found);
    return found && found->pw_shell ? found->pw_shell : "";
}

} // namespace

Shell users_shell() {
    const char* wanted = std::getenv("SHELL");
    for (const std::string& path : {std::string(wanted ? wanted : ""), shell_of_account(), std::string("/bin/bash")}) {
        if (can_start(path)) return {path, std::filesystem::path(path).filename()};
    }
    return {"/bin/sh", "sh"};
}

std::string program_folders() {
    {
        const std::lock_guard lock(folders().mutex);
        if (!folders().known.empty()) return folders().known;
    }
    const char* path = std::getenv("PATH");
    return path && *path ? path : "/usr/local/bin:/usr/bin:/bin";
}

void set_program_folders(std::string value) {
    const std::lock_guard lock(folders().mutex);
    folders().known = std::move(value);
}

std::optional<std::string> ask_shell_for_folders() {
    Command command;
    // Login and interactive: only then a shell reads all files of the user.
    // printenv, because each kind of shell writes a list in its own way.
    command.words = {users_shell().path, "-l", "-i", "-c", "echo " + std::string(kMark) + "; printenv PATH"};
    command.environment = {{"TERM", "dumb"}}; // no colours, no decorated prompt
    // Some shells add folders for the project they are in. That one may belong
    // to a stranger, and the answer is kept for all others.
    command.folder = home_folder();
    const Finished answer = run(command, kPatience, 1u << 20);
    // Fails open: what we have been given stays, and programs in the usual
    // folders are found all the same.
    const std::size_t mark = answer.output.rfind(std::string(kMark) + "\n");
    if (!answer.started || mark == std::string::npos) return std::nullopt;
    const std::size_t from = mark + kMark.size() + 1;
    std::string found = answer.output.substr(from, answer.output.find('\n', from) - from);
    if (!found.starts_with('/')) return std::nullopt;
    return found;
}

} // namespace guoi::platform
