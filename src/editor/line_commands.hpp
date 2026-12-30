// Commands that work on whole lines, at every cursor.
#pragma once

#include "editor/pane.hpp"

namespace guoi::editor {

void comment_lines(Pane& pane);          // and back when they all are comments
void move_lines(Pane& pane, bool up);
void copy_lines(Pane& pane, bool up);    // `up`: the caret stays in the upper copy
void delete_lines(Pane& pane);
void join_lines(Pane& pane);
void new_line(Pane& pane, bool above);   // an empty one next to the caret's
void select_lines(Pane& pane);           // again: one line more
void sort_lines(Pane& pane);
void change_case(Pane& pane, bool upper); // the selection, or the word at the caret

} // namespace guoi::editor
