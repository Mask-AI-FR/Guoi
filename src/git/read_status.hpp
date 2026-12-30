// What Git says about the files of a repository, read from its machine formats.
#pragma once

#include "git/repository.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace guoi::git {

// One file in the words of `git status`. Paths count from the root.
struct Entry {
    std::string path;
    std::string from;   // the old name of a renamed file
    char index = '.';   // the next commit against the last one
    char disk = '.';    // the file against the next commit
    bool conflict = false;
    bool untracked = false;
    bool own_project = false; // a submodule: a folder with a repository of its own

    // `git add -N`: Git knows that the file is there, and no line of it.
    [[nodiscard]] bool only_named() const { return index == '.' && disk == 'A'; }
    // In Git's own list for the next commit, or in conflict there.
    [[nodiscard]] bool prepared() const { return conflict || index != '.' || only_named(); }
};

struct Listing {
    std::string commit; // empty: nothing was ever committed
    std::string branch; // empty: no branch is checked out
    std::string upstream;
    bool counted = false; // Git could compare with upstream; not when that is gone from the server
    int ahead = 0;
    int behind = 0;
    std::vector<Entry> entries;
};

struct Numbers {
    int added = 0;
    int removed = 0;
    bool binary = false;
};

[[nodiscard]] Listing parse_listing(std::string_view bytes);
[[nodiscard]] std::unordered_map<std::string, Numbers> parse_numbers(std::string_view bytes);

// What happened between the last commit and the disk. Nothing for a file that
// was prepared for a commit and is gone again: neither side has it.
[[nodiscard]] std::optional<What> what_happened(const Entry& entry);

// Conflicts first, then as in the tree of files: folders before files, by name.
void sort_like_tree(std::vector<FileChange>& files);

// Asks Git for everything the window shows. Helper threads only. When Git can
// not answer, `problem` says why and nothing else is set.
[[nodiscard]] Status read_status(const std::string& root);
// "merge", "rebase", "cherry-pick", "revert": started and not finished. Else empty.
[[nodiscard]] std::string unfinished(const std::string& root);
// The file Git makes for one of these when it stops, inside its own folder.
[[nodiscard]] std::string mark_of(const std::string& busy);

// Why Git may not read or do anything in this folder, for the screen. Empty: it may.
[[nodiscard]] std::string reason_to_stay_out(const std::string& root);

// Only the list of files, for commands that must know it exactly.
struct Fresh {
    bool good = false;
    std::string problem;
    Listing listing;
};
[[nodiscard]] Fresh read_listing(const std::string& root);

// Files in conflict that still have both versions in them.
[[nodiscard]] std::vector<std::string> still_in_conflict(const std::string& root, const Listing& listing);
// The first line Git would write for the commit that ends a merge.
[[nodiscard]] std::string proposed_message(const std::string& root);

} // namespace guoi::git
