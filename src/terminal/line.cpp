#include "terminal/line.hpp"

#include <algorithm>

namespace guoi::terminal {

namespace {

// The cells from `from` up to `to` as a row of their own.
Line part(const Line& line, int from, int to) {
    Line out;
    out.cells = line.cells.substr(static_cast<std::size_t>(from), static_cast<std::size_t>(to - from));
    for (const Line::Span& span : line.spans) {
        if (span.end <= from) continue;
        out.spans.push_back({std::min(span.end, to) - from, span.style});
        if (span.end >= to) break;
    }
    for (const auto& [cell, signs] : line.marks) {
        if (cell >= from && cell < to) out.marks.emplace_back(cell - from, signs);
    }
    return out;
}

} // namespace

void append_sign(std::string& text, char32_t sign) {
    const auto byte = [&text](char32_t value) { text.push_back(static_cast<char>(value)); };
    if (sign < 0x80) return byte(sign);
    if (sign < 0x800) {
        byte(0xC0 | (sign >> 6));
    } else if (sign < 0x10000) {
        byte(0xE0 | (sign >> 12));
        byte(0x80 | ((sign >> 6) & 0x3F));
    } else {
        byte(0xF0 | (sign >> 18));
        byte(0x80 | ((sign >> 12) & 0x3F));
        byte(0x80 | ((sign >> 6) & 0x3F));
    }
    byte(0x80 | (sign & 0x3F));
}

void add_cell(Line& line, char32_t sign, const Style& style) {
    line.cells.push_back(sign);
    const int end = static_cast<int>(line.cells.size());
    if (!line.spans.empty() && line.spans.back().style == style) line.spans.back().end = end;
    else line.spans.push_back({end, style});
}

void trim(Line& line) {
    while (!line.spans.empty()) {
        Line::Span& last = line.spans.back();
        // A coloured end of a row is something one can see.
        if (last.style.behind != Colour{} || last.style.swapped || last.style.underlined || last.style.crossed_out) return;
        const int begin = line.spans.size() > 1 ? line.spans[line.spans.size() - 2].end : 0;
        while (last.end > begin && line.cells.back() == 0) {
            line.cells.pop_back();
            --last.end;
        }
        if (last.end > begin) return;
        line.spans.pop_back();
    }
}

std::string whole_text_of(const Line& line, int from, int to) {
    std::string out;
    auto marks = line.marks.begin();
    to = std::min(to, static_cast<int>(line.cells.size()));
    for (int cell = std::max(from, 0); cell < to; ++cell) {
        const char32_t sign = line.cells[static_cast<std::size_t>(cell)];
        if (sign == kSecondHalf) continue;
        append_sign(out, sign == 0 ? U' ' : sign);
        while (marks != line.marks.end() && marks->first < cell) ++marks;
        if (marks != line.marks.end() && marks->first == cell) {
            for (const char32_t mark : marks->second) append_sign(out, mark);
        }
    }
    return out;
}

std::string text_of(const Line& line, int from, int to) {
    std::string out = whole_text_of(line, from, to);
    out.erase(out.find_last_not_of(' ') + 1);
    return out;
}

Line joined(std::span<const Line> rows, int width) {
    Line out;
    if (!rows.empty()) out.continues = rows.front().continues;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const Line& row = rows[i];
        const int start = static_cast<int>(out.cells.size());
        out.cells += row.cells;
        for (const Line::Span& span : row.spans) out.spans.push_back({start + span.end, span.style});
        for (const auto& [cell, signs] : row.marks) out.marks.emplace_back(start + cell, signs);
        if (i + 1 == rows.size()) break;
        // Rows are kept without the empty cells at their ends; here they count.
        // One is missing where a wide sign had no room: that one was never there.
        const std::u32string& next = rows[i + 1].cells;
        const bool wide_next = next.size() > 1 && next[1] == kSecondHalf;
        const int size = static_cast<int>(row.cells.size());
        for (int cell = size; cell < width && !(wide_next && size == width - 1); ++cell) add_cell(out, 0, {});
    }
    return out;
}

std::vector<Line> broken(const Line& line, int columns) {
    std::vector<Line> out;
    const int size = static_cast<int>(line.cells.size());
    int from = 0;
    do {
        int to = std::min(from + columns, size);
        // A wide sign never gets torn into two rows.
        if (to < size && line.cells[static_cast<std::size_t>(to)] == kSecondHalf && to - from > 1) --to;
        out.push_back(part(line, from, to));
        out.back().continues = from > 0 || line.continues;
        trim(out.back());
        from = to;
    } while (from < size);
    return out;
}

} // namespace guoi::terminal
