// The list of everything the editor can do.
#pragma once

#include "editor/pane.hpp"

#include <vector>

namespace guoi::editor {

[[nodiscard]] std::vector<keys::Command> commands_of(Pane& pane);

} // namespace guoi::editor
