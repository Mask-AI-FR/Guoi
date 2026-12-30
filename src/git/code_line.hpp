// One line of code for the screen, on a grid of cells: its text with tabs as
// spaces, the colours of its pieces, and where marked words are.
#pragma once

#include "git/word_difference.hpp"
#include "syntax/syntax.hpp"

#include <bamboo/ui/text_run.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace guoi::git {

struct CodeText {
    std::string text;
    std::vector<bamboo::TextRun> runs; // together the same text
};
[[nodiscard]] CodeText code_text(std::string_view line, const std::vector<syntax::Span>& colours);

struct Cells { // of the grid, `to` not included
    int from = 0;
    int to = 0;
};
[[nodiscard]] Cells cells_of(std::string_view line, const Piece& piece);

} // namespace guoi::git
