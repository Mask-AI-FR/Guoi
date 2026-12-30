// What the keys that write do, at every cursor.
#pragma once

#include "editor/pane.hpp"

#include <string_view>

namespace guoi::editor {

// Letters and signs as they come from the keyboard, with closing brackets.
void type_text(Pane& pane, std::string_view typed);
// Text that comes from elsewhere: no brackets are added.
void put_text(Pane& pane, std::string_view text);

void press_enter(Pane& pane);
// With `word` up to the start or the end of a word.
void press_backspace(Pane& pane, bool word);
void press_delete(Pane& pane, bool word);
// Moves whole lines when something is selected.
void press_tab(Pane& pane);
void indent_lines(Pane& pane);
void outdent_lines(Pane& pane);

} // namespace guoi::editor
