// What changes a repository, each as one step from start to end. They block:
// only from a helper thread, and one at a time per repository.
#pragma once

#include "git/repository.hpp"

#include <string>
#include <vector>

namespace guoi::git {

// Paths are full everywhere here.
[[nodiscard]] Outcome commit_files(const std::string& root, const std::string& message, const std::vector<std::string>& paths);
[[nodiscard]] Outcome undo_file(const std::string& root, const std::string& path);
[[nodiscard]] Outcome write_author(const std::string& root, const std::string& name, const std::string& email);

[[nodiscard]] std::vector<Branch> list_branches(const std::string& root);
[[nodiscard]] Outcome switch_branch(const std::string& root, const std::string& branch);
[[nodiscard]] Outcome make_branch(const std::string& root, const std::string& typed);
// "my new idea" -> "my-new-idea". Empty when nothing usable is left.
[[nodiscard]] std::string branch_name_from(std::string_view typed);

[[nodiscard]] Outcome push_branch(const std::string& root);
[[nodiscard]] Outcome push_as_new_branch(const std::string& root);
[[nodiscard]] Outcome pull_branch(const std::string& root);

[[nodiscard]] Outcome finish_started(const std::string& root);
// Several commits can be picked, or taken back, in one go in a terminal. True when
// others wait behind the one that stopped. Asked before that one is committed:
// afterwards Git does not know any more which one it was.
[[nodiscard]] bool others_wait(const std::string& root, const std::string& busy);
// Tells Git to go on with what it started, {"rebase", "--continue"} for example,
// until the end or the next place in conflict. `done` is said at the end.
[[nodiscard]] Outcome go_on(const std::string& root, std::vector<std::string> words, const std::string& done);
[[nodiscard]] Outcome give_up_started(const std::string& root);

[[nodiscard]] Outcome make_repository(const std::string& folder);

// `change` helps with a file that got a new name. It may be nothing.
[[nodiscard]] Versions read_versions(const std::string& root, const FileChange* change, const std::string& path);

// The path as Git counts it, from the root.
[[nodiscard]] std::string inside(const std::string& root, const std::string& path);

} // namespace guoi::git
