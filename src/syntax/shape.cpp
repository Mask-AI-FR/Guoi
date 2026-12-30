#include "syntax/shape.hpp"

#include <string_view>

namespace guoi::syntax {

namespace {

constexpr int kTab = 4;
constexpr std::size_t kLongestClosing = 4; // "\end"

bool closing(std::string_view start) {
    return start.starts_with('}') || start.starts_with(')') || start.starts_with(']') || start.starts_with("</") ||
           start.starts_with("```") || start.starts_with("~~~") || start == "\\end";
}

} // namespace

Shape::Shape(const text::Text& text) {
    read(text);
    // From the end to the start, with the lines that may still end something.
    std::vector<int> open;
    const int count = line_count();
    for (int line = count - 1; line >= 0; --line) {
        Line& here = m_lines[static_cast<std::size_t>(line)];
        if (here.first == '\0') {
            here.next_not_deeper = line + 1;
            continue;
        }
        while (!open.empty() && indent(open.back()) > here.indent) open.pop_back();
        here.next_not_deeper = open.empty() ? count : open.back();
        open.push_back(line);
    }
}

void Shape::read(const text::Text& text) {
    m_lines.resize(static_cast<std::size_t>(text.line_count()));
    std::size_t line = 0;
    std::string start; // the first signs of the line, for lines cut in two by a block
    text.each_block(0, text.size(), [&](std::string_view block) {
        for (const char c : block) {
            if (c == '\n') {
                m_lines[line].closes = closing(start);
                start.clear();
                ++line;
                continue;
            }
            Line& here = m_lines[line];
            if (here.first != '\0') {
                if (start.size() < kLongestClosing) start += c;
            } else if (c == ' ' || c == '\t' || c == '\r') {
                ++here.column;
                here.indent += c == '\t' ? kTab : c == ' ' ? 1 : 0;
            } else {
                here.first = c;
                start = c;
            }
        }
    });
    m_lines[line].closes = closing(start);
}

int Shape::without_blanks(int line) const {
    while (line > 0 && blank(line)) --line;
    return line;
}

int Shape::last_deeper(int line) const { return without_blanks(at(line).next_not_deeper - 1); }

} // namespace guoi::syntax
