// What somebody is about to commit: the message, and which files go in. Only
// decisions, nothing on screen.
#pragma once

#include "git/repository.hpp"

#include <set>
#include <string>
#include <vector>

namespace guoi::git {

struct Draft {
    std::string message;
    std::set<std::string> left_out; // full paths; every other file goes in
};

// Files that went in or were undone are not "left out" any more: when they
// change again, they are chosen again.
void forget_gone_files(Draft& draft, const Status& status);

[[nodiscard]] bool is_chosen(const Draft& draft, const Status& status, const FileChange& change);
// False when what was started decides about this file: a merge takes along what
// Git has ready for it, a rebase takes every file Git knows and no other.
[[nodiscard]] bool can_choose(const Status& status, const FileChange& change);
[[nodiscard]] std::vector<std::string> chosen_files(const Draft& draft, const Status& status);

struct CommitButton {
    std::string words;
    bool enabled = false;
    std::string tip; // why it cannot be pressed, or its shortcut
};
[[nodiscard]] CommitButton commit_button(const Draft& draft, const Status& status, bool working);
// The same without numbers. `busy` is status.busy: "Finish the merge".
[[nodiscard]] std::string words_for_commit(const std::string& busy);

} // namespace guoi::git
