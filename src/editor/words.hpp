// Words inside a line: what Ctrl with an arrow jumps over and what a double
// click selects.
#pragma once

#include <string_view>

namespace guoi::editor {

[[nodiscard]] bool is_word_letter(char32_t codepoint);

struct WordRange {
    int from = 0;
    int to = 0;
    [[nodiscard]] bool empty() const { return from == to; }
};
// The word that `column` is in or next to; else the signs or the space there.
[[nodiscard]] WordRange word_at(std::string_view line, int column);
// The start of the word before `column`, and the end of the one after it.
[[nodiscard]] int word_left(std::string_view line, int column);
[[nodiscard]] int word_right(std::string_view line, int column);

} // namespace guoi::editor
