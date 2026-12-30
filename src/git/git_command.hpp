// The git program, used in two ways. Looking changes nothing and runs nothing
// that the folder brought along. Telling works as in a terminal, hooks included.
// Both block: only from a helper thread.
#pragma once

#include "platform/process.hpp"

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::git {

using Environment = std::vector<std::pair<std::string, std::string>>;

struct Words {
    std::vector<std::string> words; // without "git"
    std::string input;
    Environment environment;
    double seconds = 60;
    std::size_t most_output = 64u << 20;
};

using Reply = platform::Finished;
[[nodiscard]] bool good(const Reply& reply);

[[nodiscard]] Reply look(const std::string& root, Words words);
[[nodiscard]] Reply tell(const std::string& root, Words words);

// Input for tell() with --pathspec-from-file=- --pathspec-file-nul: each path
// means exactly that one file, whatever signs are in its name.
[[nodiscard]] std::string path_list(const std::vector<std::string>& paths);

// One line of the settings. Git writes the first and the last word of a key in
// small letters: "remote.Bakery.uploadpack".
struct Setting {
    std::string key;
    std::string value;
    bool own = false; // from the folder, not from the user
};

// Git LFS writes these lines into a folder's settings itself. They run only a
// program the user installed.
[[nodiscard]] bool is_known_filter(std::string_view key, std::string_view value);

// What Git is set to in one folder: the user's files and the folder's own.
class Settings {
public:
    [[nodiscard]] static Settings of(const std::string& root, Environment environment = {});
    // False when Git could not say; `failure` then tells why.
    [[nodiscard]] bool readable() const { return m_readable; }
    [[nodiscard]] const Reply& failure() const { return m_failure; }

    [[nodiscard]] std::string value(std::string_view key) const; // empty when not set
    [[nodiscard]] std::vector<std::string> remotes() const;
    // Where this branch goes when it is pushed: "origin". Empty: nowhere yet.
    [[nodiscard]] std::string remote_for(const std::string& branch) const;
    // The same for people: "GitHub". Its own name when the address says nothing.
    [[nodiscard]] std::string place_of(const std::string& remote) const;
    // Where new commits for this branch come from, for people. Not always where
    // it is pushed to, and "main" when it follows that branch on this computer.
    [[nodiscard]] std::string source_for(const std::string& branch) const;
    [[nodiscard]] bool knows_author() const;
    // The lines a folder brings along, without those the user's own files have too.
    [[nodiscard]] std::vector<Setting> only_here() const;
    // `git status` runs the filters a folder's own settings name, and a folder
    // may come from anywhere. This turns those off; the user's own keep working.
    [[nodiscard]] Environment without_own_filters() const;

    [[nodiscard]] static Settings parse(std::string_view listed);

private:
    std::vector<Setting> m_entries;
    bool m_readable = false;
    Reply m_failure;
};

// "refs/heads/main" -> "main"
[[nodiscard]] std::string branch_of(std::string_view ref);

// The folder where Git keeps everything of a repository. It is not always
// root/.git: a second working folder and a submodule have a file there that
// points to it.
[[nodiscard]] std::string git_folder(const std::string& root);

} // namespace guoi::git
