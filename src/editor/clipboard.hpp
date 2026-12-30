// Cut, copy and paste, at every cursor.
#pragma once

#include "editor/pane.hpp"

namespace guoi::editor {

// Without a selection both take the whole line.
void copy(Pane& pane);
void cut(Pane& pane);
// A whole line goes above the caret's. Several lines get the indent of the
// place they come to.
void paste(Pane& pane);

} // namespace guoi::editor
