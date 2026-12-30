// Folding parts of the file away and opening them again.
#pragma once

#include "editor/pane.hpp"

namespace guoi::editor {

// A caret inside the part moves to the end of the line that stays.
void fold_part(Pane& pane, syntax::Fold part);
void toggle_part(Pane& pane, syntax::Fold part);
void fold_here(Pane& pane);   // the smallest open part around each caret
void unfold_here(Pane& pane);
void fold_all(Pane& pane);
void unfold_all(Pane& pane);

} // namespace guoi::editor
