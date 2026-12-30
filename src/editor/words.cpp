#include "editor/words.hpp"

#include "text/columns.hpp"

#include <algorithm>
#include <array>

namespace guoi::editor {

namespace {

enum class Sort { space, word, sign };

struct Span {
    char32_t from;
    char32_t to; // the last one
};

// No letters: the signs of Latin-1 without the three among them that are some
// (a and o set high, and the micro), times and divided, all dashes, quotes,
// arrows and boxes, and the marks of Chinese and Japanese.
constexpr std::array<Span, 8> kSigns = {{
    {0x80, 0xA9},
    {0xAB, 0xB4},
    {0xB6, 0xB9},
    {0xBB, 0xBF},
    {0xD7, 0xD7},
    {0xF7, 0xF7},
    {0x2000, 0x2BFF},
    {0x3000, 0x303F},
}};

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
    return std::ranges::none_of(kSigns, [codepoint](const Span& signs) { return codepoint >= signs.from && codepoint <= signs.to; });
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
