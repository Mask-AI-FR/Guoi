// The bars beside the line numbers: one per function and per class, or one per
// part that can be folded in a file without functions.
#pragma once

#include "syntax/syntax.hpp"
#include "text/text.hpp"

#include <utility>
#include <vector>

namespace guoi::editor {

struct Bar {
    int first_line = 0; // the lines beside it
    int last_line = 0;
    syntax::Fold whole; // what a click folds: a class with all its functions
};

// The bars from the first to the last of two lines, in order, never over each other.
[[nodiscard]] std::vector<Bar> bars(const std::vector<syntax::Symbol>& symbols, const std::vector<syntax::Fold>& folds, const text::Text& text,
                                    std::pair<int, int> lines);
// The bar beside a line, or nothing.
[[nodiscard]] const Bar* bar_at(const std::vector<Bar>& bars, int line);

} // namespace guoi::editor
