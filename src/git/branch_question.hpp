// "New branch": asks for a name and makes it. Used by the menu of the branch,
// the list of changes and the list of commands.
#pragma once

#include "git/repository.hpp"

#include <memory>

namespace guoi::git {

void ask_for_branch(const std::shared_ptr<Repository>& repository, Repository::Answer answer);

} // namespace guoi::git
