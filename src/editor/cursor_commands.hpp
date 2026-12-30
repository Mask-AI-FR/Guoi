// Commands that make cursors and selections.
#pragma once

#include "editor/pane.hpp"

namespace guoi::editor {

void add_next_match(Pane& pane);  // selects the word first, then the next same one too
void select_all_matches(Pane& pane);
void add_cursor(Pane& pane, bool above);
void grow_selection(Pane& pane);
void shrink_selection(Pane& pane);
void go_to_bracket(Pane& pane);

} // namespace guoi::editor
