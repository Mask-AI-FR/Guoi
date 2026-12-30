#include "editor/line.hpp"

#include "text/columns.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace guoi::editor {

namespace {

constexpr int kStopEvery = 512;

// How many bytes from `at` are plain letters and signs, one cell each. Looks at
// eight at a time: nearly every line of code is only that.
int plain_run(std::string_view bytes, int at, int end) {
    const int start = at;
    constexpr std::uint64_t kHigh = 0x8080808080808080u;
    constexpr std::uint64_t kSpaces = 0x2020202020202020u;
    constexpr std::uint64_t kOnes = 0x0101010101010101u;
    for (; at + 8 <= end; at += 8) {
        std::uint64_t word = 0;
        std::memcpy(&word, bytes.data() + at, sizeof(word));
        if (((word | (word - kSpaces) | (word + kOnes)) & kHigh) != 0) break;
    }
    while (at < end && bytes[static_cast<std::size_t>(at)] >= 0x20 && bytes[static_cast<std::size_t>(at)] < 0x7F) ++at;
    // The last one may carry an accent that follows it.
    const bool more = at < static_cast<int>(bytes.size()) && static_cast<unsigned char>(bytes[static_cast<std::size_t>(at)]) >= 0x80;
    return more && at > start ? at - start - 1 : at - start;
}

struct Spot {
    int column = 0;
    int cell = 0;
};

Spot after(std::string_view bytes, int tab_size, Spot at) {
    const text::Shown next = text::shown_at(bytes, at.column, at.cell, tab_size);
    return {next.next, at.cell + next.cells};
}

// Goes on from `at` to the character that holds `cell`, or to the end.
Spot walk(std::string_view bytes, int tab_size, Spot at, int cell) {
    const int size = static_cast<int>(bytes.size());
    while (at.column < size) {
        // Plain letters that end before the cell cannot hold it.
        if (const int run = plain_run(bytes, at.column, std::min(size, at.column + cell - at.cell)); run > 0) {
            at = {at.column + run, at.cell + run};
            continue;
        }
        const Spot next = after(bytes, tab_size, at);
        if (next.cell > cell) break;
        at = next;
    }
    return at;
}

bool is_space(std::string_view bytes, int column) { return bytes[static_cast<std::size_t>(column)] == ' ' || bytes[static_cast<std::size_t>(column)] == '\t'; }

// Where the piece behind [start, end) starts: at the word that stands across the
// edge, or at the edge when that word alone is wider than the window.
Spot start_of_next(const Line& line, const Spot& start, const Spot& end) {
    const std::string_view bytes = line.bytes();
    int word = end.column;
    while (word > start.column && !is_space(bytes, word - 1)) --word;
    if (word <= start.column || word <= line.indent()) return end;
    if (plain_run(bytes, word, end.column) == end.column - word) return {word, end.cell - (end.column - word)};
    return {word, line.cell_of(word)};
}

} // namespace

Line::Line(std::string bytes, int tab_size) : m_bytes(std::move(bytes)), m_tab_size(std::max(tab_size, 1)) {
    const std::string_view view = m_bytes;
    m_indent = static_cast<int>(std::min(view.find_first_not_of(" \t"), view.size()));
    int column = 0;
    int next_stop = kStopEvery;
    while (column < size()) {
        if (column >= next_stop) {
            m_stops.push_back({column, m_cells});
            next_stop = column + kStopEvery;
        }
        if (const int run = plain_run(view, column, std::min(size(), next_stop)); run > 0) {
            column += run;
            m_cells += run;
            continue;
        }
        const text::Shown next = text::shown_at(view, column, m_cells, m_tab_size);
        column = next.next;
        m_cells += next.cells;
    }
}

Line::Stop Line::stop_before_column(int column) const {
    const auto after = std::partition_point(m_stops.begin(), m_stops.end(), [column](const Stop& stop) { return stop.column <= column; });
    return after == m_stops.begin() ? Stop{} : *std::prev(after);
}

Line::Stop Line::stop_before_cell(float cell) const {
    const auto after = std::partition_point(m_stops.begin(), m_stops.end(), [cell](const Stop& stop) { return static_cast<float>(stop.cell) <= cell; });
    return after == m_stops.begin() ? Stop{} : *std::prev(after);
}

int Line::cell_of(int column) const {
    column = std::clamp(column, 0, size());
    if (column == size()) return m_cells;
    Stop at = stop_before_column(column);
    while (at.column < column) {
        if (const int run = plain_run(m_bytes, at.column, column); run > 0) {
            at = {at.column + run, at.cell + run};
            continue;
        }
        const text::Shown next = text::shown_at(m_bytes, at.column, at.cell, m_tab_size);
        if (next.next > column) break; // between a letter and its accent
        at = {next.next, at.cell + next.cells};
    }
    return at.cell;
}

int Line::column_at(float cell, bool nearest) const {
    const Stop start = stop_before_cell(cell);
    const Spot at = walk(m_bytes, m_tab_size, {start.column, start.cell}, static_cast<int>(std::min(cell, static_cast<float>(m_cells))));
    if (!nearest || at.column == size()) return at.column;
    const Spot next = after(m_bytes, m_tab_size, at);
    return cell < static_cast<float>(at.cell + next.cell) / 2.0f ? at.column : next.column;
}

Pieces pieces_of(const Line& line, int width) {
    Pieces out;
    if (width <= 0 || line.cells() <= width) return out;
    out.indent = std::min(line.cell_of(line.indent()), width / 2);
    const std::string_view bytes = line.bytes();
    Spot start; // of the present piece
    int room = width;
    while (line.cells() - start.cell > room) {
        Spot end = walk(bytes, line.tab_size(), start, start.cell + room);
        if (end.column == start.column) end = after(bytes, line.tab_size(), start); // wider than the window
        // Spaces at the end of a piece may stand over its edge: nobody sees them.
        while (end.column < line.size() && is_space(bytes, end.column)) end = after(bytes, line.tab_size(), end);
        if (end.column == line.size()) break;
        start = start_of_next(line, start, end);
        out.starts.push_back(start.column);
        room = std::max(width - out.indent, 1);
    }
    return out;
}

} // namespace guoi::editor
