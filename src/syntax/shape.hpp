// How the lines of a text are indented: what people see before they read.
#pragma once

#include "text/text.hpp"

#include <cstdint>
#include <vector>

namespace guoi::syntax {

class Shape {
public:
    explicit Shape(const text::Text& text);

    [[nodiscard]] int line_count() const { return static_cast<int>(m_lines.size()); }
    [[nodiscard]] bool blank(int line) const { return at(line).first == '\0'; }
    [[nodiscard]] int indent(int line) const { return at(line).indent; }
    // The first sign of a line that is no space, and where it is in bytes.
    [[nodiscard]] char first(int line) const { return at(line).first; }
    [[nodiscard]] int first_column(int line) const { return at(line).column; }

    // True for "}", "]);", "</div>" and "```": lines that close something and
    // stay visible when it is folded.
    [[nodiscard]] bool closes(int line) const { return at(line).closes; }
    // The last line with something on it, not after `line`.
    [[nodiscard]] int without_blanks(int line) const;
    // The last line of what is indented deeper below `line`. `line` when nothing is.
    [[nodiscard]] int last_deeper(int line) const;

private:
    struct Line {
        int indent = 0;
        int column = 0;
        int next_not_deeper = 0;
        char first = '\0';
        bool closes = false;
    };
    [[nodiscard]] const Line& at(int line) const { return m_lines[static_cast<std::size_t>(line)]; }
    void read(const text::Text& text);

    std::vector<Line> m_lines;
};

} // namespace guoi::syntax
