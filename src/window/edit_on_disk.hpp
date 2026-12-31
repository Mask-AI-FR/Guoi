// Changes in files nobody has open, such as when a function gets a new name
// in the whole project.
#pragma once

#include "lsp/servers.hpp"

#include <functional>
#include <string>
#include <vector>

namespace guoi::window {

struct EditedFiles {
    int changed = 0;
    std::vector<std::string> failed; // names of the files that stayed as they were
};
// Blocks: only from a helper thread.
[[nodiscard]] EditedFiles edit_on_disk(const std::vector<lsp::FileEdit>& edits);
// The same on a helper thread, then `then` on the window thread. The app does not
// end in the middle of it: a new name in half of the files would be worse than
// the old one in all.
void edit_in_background(std::vector<lsp::FileEdit> edits, std::function<void(const EditedFiles&)> then);

} // namespace guoi::window
