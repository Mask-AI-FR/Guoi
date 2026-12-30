// "Undo changes" for one file, asked first when something would leave the
// screen. Used by the list of changes and by the view of a difference.
#pragma once

#include "git/repository.hpp"

#include <memory>

namespace guoi::git {

void ask_to_undo(const std::shared_ptr<Repository>& repository, const FileChange& change);

} // namespace guoi::git
