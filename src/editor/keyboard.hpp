// What the view does with keys that are no commands.
#pragma once

#include "editor/pane.hpp"

namespace guoi::editor {

// True when the key is taken.
[[nodiscard]] bool press_key(Pane& pane, int key, int mods);

} // namespace guoi::editor
