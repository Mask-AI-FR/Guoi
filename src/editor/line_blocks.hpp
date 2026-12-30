// The lines the cursors touch, for everything that works on whole lines.
#pragma once

#include "editor/pane.hpp"

#include <vector>

namespace guoi::editor {

struct LineBlock {
    int first = 0;
    int last = 0;
};

// In order, every line once, neighbours joined. A selection that ends at the
// very start of a line does not touch that line. A folded part is one block.
[[nodiscard]] std::vector<LineBlock> touched_lines(const Pane& pane);

// Edits that put something at the start of lines, or take it away there: what
// was selected from the start of a line stays selected from there.
void change_lines(Pane& pane, std::vector<text::Edit> edits);

} // namespace guoi::editor
