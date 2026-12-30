// Moving the carets with the keyboard.
#pragma once

#include "editor/pane.hpp"

namespace guoi::editor {

enum class Motion { left, right, word_left, word_right, up, down, page_up, page_down, line_start, line_end, text_start, text_end };

// With `select` the text between the old and the new place gets selected.
void move_carets(Pane& pane, Motion motion, bool select);

// Where one caret goes. Hidden lines are jumped over.
[[nodiscard]] Cursor moved_caret(const Pane& pane, const Cursor& cursor, Motion motion, bool select);

} // namespace guoi::editor
