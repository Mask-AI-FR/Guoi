// What Git says, in words for people who never learned Git: what happened and
// what to do next.
#pragma once

#include "git/git_command.hpp"
#include "git/repository.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace guoi::git {

enum class Doing { looking, committing, undoing, switching, branching, pushing, pulling, finishing, creating };

// Why it did not work, and what would help. `place` is who we talked to, such
// as "GitHub".
[[nodiscard]] Outcome failure(const Reply& reply, Doing doing, const std::string& place = {});

// Git's own words without its prefixes, hints and passwords. A few lines at most.
[[nodiscard]] std::string said(std::string_view errors);

// Addresses can hold a name and a password: "https://name:password@host/".
[[nodiscard]] std::string without_passwords(std::string_view text);

// "GitHub" for git@github.com:shop/bakery.git. Empty for a folder.
[[nodiscard]] std::string name_of_place(std::string_view address);

// A file name for the screen: line breaks and broken letters become a sign.
[[nodiscard]] std::string printable(std::string_view name);
[[nodiscard]] std::string file_name(std::string_view path);

// "1 file", "2 files"
[[nodiscard]] std::string count(int number, std::string_view one, std::string_view many);
// "a.py", "a.py and b.py", "a.py, b.py and 3 more"
[[nodiscard]] std::string names(const std::vector<std::string>& paths);
// What a button says that undoes this change.
[[nodiscard]] std::string words_for_undo(What what);
// For files in conflict: "Open it, choose what stays, then commit."
[[nodiscard]] std::string how_to_solve(const std::vector<std::string>& paths, std::string_view then);

} // namespace guoi::git
