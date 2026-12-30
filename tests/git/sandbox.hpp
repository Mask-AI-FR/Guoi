// A throwaway folder with repositories in it, cut off from the settings, the
// trash and the projects of whoever runs the tests.
#pragma once

#include "git/repository.hpp"
#include "platform/files.hpp"
#include "platform/process.hpp"
#include "platform/tasks.hpp"
#include "settings/settings.hpp"

#include <doctest/doctest.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace guoi::git {

namespace fs = std::filesystem;

struct Sandbox {
    fs::path path;

    Sandbox() {
        platform::settle(); // nobody may read the environment while it changes
        std::string name = (fs::temp_directory_path() / "guoi-git-XXXXXX").string();
        path = ::mkdtemp(name.data());
        ::setenv("HOME", (path / "home").c_str(), 1);
        ::setenv("XDG_DATA_HOME", (path / "data").c_str(), 1);
        ::setenv("XDG_CONFIG_HOME", (path / "config").c_str(), 1);
        ::setenv("XDG_STATE_HOME", (path / "state").c_str(), 1);
        ::setenv("GIT_CONFIG_GLOBAL", (path / "gitconfig").c_str(), 1);
        ::setenv("GIT_CONFIG_NOSYSTEM", "1", 1);
        write(path / "gitconfig", "[init]\n\tdefaultBranch = main\n");
    }
    ~Sandbox() {
        settings::finish_remembered();
        platform::settle();
        fs::remove_all(path);
    }
    Sandbox(const Sandbox&) = delete;
    Sandbox& operator=(const Sandbox&) = delete;

    static void write(const fs::path& file, std::string_view text) { REQUIRE(platform::write_file(file, text)); }
    static std::string read(const fs::path& file) {
        const auto text = platform::read_file(file);
        return text ? *text : "(no file)";
    }

    // Runs Git as somebody in a terminal would, and gives back what it printed.
    static std::string git(const fs::path& folder, std::vector<std::string> words) {
        const auto reply = attempt(folder, std::move(words));
        INFO(reply.output, reply.errors);
        REQUIRE(reply.code == 0);
        return reply.output;
    }
    static platform::Finished attempt(const fs::path& folder, std::vector<std::string> words) {
        words.insert(words.begin(), "git");
        // A minute between commits, so that "newest first" means something.
        static int minute = 0;
        const std::string date = std::to_string(1'800'000'000 + 60 * ++minute) + " +0000";
        return platform::run({.words = std::move(words), .folder = folder.string(), .environment = {{"GIT_COMMITTER_DATE", date}, {"GIT_AUTHOR_DATE", date}, {"GIT_EDITOR", "true"}}});
    }

    // An empty repository that knows an author.
    [[nodiscard]] std::string repository(const std::string& name) const {
        const fs::path root = path / name;
        fs::create_directories(root);
        git(root, {"init", "--quiet"});
        git(root, {"config", "user.name", "Ada Test"});
        git(root, {"config", "user.email", "ada@example.org"});
        return root.string();
    }
    static void commit_all(const fs::path& root, const std::string& message = "Save") {
        git(root, {"add", "--all"});
        git(root, {"commit", "--quiet", "--message", message});
    }

    // The names of the files in the trash.
    [[nodiscard]] std::vector<std::string> trash() const {
        std::vector<std::string> out;
        std::error_code error;
        for (const auto& entry : fs::directory_iterator(path / "data/Trash/files", error)) out.push_back(entry.path().filename().string());
        std::sort(out.begin(), out.end());
        return out;
    }
    [[nodiscard]] std::string in_trash(const std::string& name) const { return read(path / "data/Trash/files" / name); }
};

} // namespace guoi::git
