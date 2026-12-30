// What one row shows: only the characters inside the window, tabs as spaces,
// each with its colour.
#pragma once

#include "editor/layout.hpp"
#include "syntax/syntax.hpp"

#include <bamboo/ui/text_run.hpp>

#include <string>
#include <vector>

namespace guoi::editor {

// Letters an input method is still putting together, shown at the caret before
// they are part of the text.
struct Unfinished {
    int column = 0;
    std::string text;
};

struct RowText {
    std::string text;
    std::vector<bamboo::TextRun> runs;
    int cell = 0; // of the row, where the text starts
};

// What a row is made of.
struct RowSource {
    const Line& line;
    const Layout::Row& row;
    const std::vector<syntax::Span>& colours;
    const Unfinished* unfinished = nullptr;
};

// `from` and `to` are the cells of the row that can be seen.
[[nodiscard]] RowText row_text(const RowSource& source, int from, int to);

} // namespace guoi::editor
