// Changes in files nobody has open, such as when a function gets a new name
// in the whole project.
#pragma once

#include "lsp/servers.hpp"

#include <string>
#include <vector>

namespace guoi::window {

struct EditedFiles {
    int changed = 0;
    std::vector<std::string> failed; // names of the files that stayed as they were
};
// Blocks: only from a helper thread.
[[nodiscard]] EditedFiles edit_on_disk(const std::vector<lsp::FileEdit>& edits);

} // namespace guoi::window
