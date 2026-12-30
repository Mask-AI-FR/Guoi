#include "editor/words.hpp"

#include "text/columns.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

enum class Sort { space, word, sign };

Sort sort_of(char32_t codepoint) {
    if (codepoint == U' ' || codepoint == U'\t' || codepoint == 0xA0) return Sort::space;
    return is_word_letter(codepoint) ? Sort::word : Sort::sign;
}

Sort sort_at(std::string_view line, int column) { return sort_of(text::decode(line, static_cast<std::size_t>(column)).codepoint); }

int run_left(std::string_view line, int column, Sort sort) {
    while (column > 0) {
        const int before = text::previous_character(line, column);
        if (sort_at(line, before) != sort) break;
        column = before;
    }
    return column;
}

int run_right(std::string_view line, int column, Sort sort) {
    while (column < static_cast<int>(line.size()) && sort_at(line, column) == sort) column = text::next_character(line, column);
    return column;
}

} // namespace

bool is_word_letter(char32_t codepoint) {
    if (codepoint < 0x80) return (codepoint >= U'0' && codepoint <= U'9') || (codepoint | 0x20) - U'a' < 26 || codepoint == U'_';
    // Accented and foreign letters are words; quotes, dashes and arrows are not.
    const bool sign = codepoint < 0xC0 || codepoint == 0xD7 || codepoint == 0xF7 || (codepoint >= 0x2000 && codepoint < 0x2C00) ||
                      (codepoint >= 0x3000 && codepoint < 0x3040);
    return !sign || codepoint == 0xAA || codepoint == 0xB5 || codepoint == 0xBA;
}

WordRange word_at(std::string_view line, int column) {
    column = std::clamp(column, 0, static_cast<int>(line.size()));
    const bool at_end = column == static_cast<int>(line.size());
    if (line.empty()) return {};
    const int before = text::previous_character(line, column);
    // Next to a word is as good as in it: the caret stands between two letters.
    const bool use_before = at_end || (column > 0 && sort_at(line, before) == Sort::word && sort_at(line, column) != Sort::word);
    const Sort sort = sort_at(line, use_before ? before : column);
    return {run_left(line, column, sort), run_right(line, column, sort)};
}

int word_left(std::string_view line, int column) {
    column = run_left(line, column, Sort::space);
    if (column == 0) return 0;
    return run_left(line, column, sort_at(line, text::previous_character(line, column)));
}

int word_right(std::string_view line, int column) {
    column = run_right(line, column, Sort::space);
    if (column >= static_cast<int>(line.size())) return static_cast<int>(line.size());
    return run_right(line, column, sort_at(line, column));
}

} // namespace guoi::editor
