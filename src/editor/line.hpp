// One line as the screen shows it: which cell every byte is in, and where it
// breaks when long lines go on below.
#pragma once

#include <string>
#include <vector>

namespace guoi::editor {

class Line {
public:
    Line() = default;
    Line(std::string bytes, int tab_size);

    [[nodiscard]] const std::string& bytes() const { return m_bytes; }
    [[nodiscard]] int tab_size() const { return m_tab_size; }
    [[nodiscard]] int size() const { return static_cast<int>(m_bytes.size()); }
    [[nodiscard]] int cells() const { return m_cells; }
    [[nodiscard]] int cell_of(int column) const;
    // The character whose cell holds `cell`; its nearer edge when `nearest` is set.
    [[nodiscard]] int column_at(float cell, bool nearest) const;
    // Bytes of spaces and tabs before the first word.
    [[nodiscard]] int indent() const { return m_indent; }

private:
    // A place every few hundred bytes. A file can be one line of a megabyte,
    // and walking it from the start for every question would take too long.
    struct Stop {
        int column = 0;
        int cell = 0;
    };
    [[nodiscard]] Stop stop_before_column(int column) const;
    [[nodiscard]] Stop stop_before_cell(float cell) const;

    std::string m_bytes;
    std::vector<Stop> m_stops;
    int m_tab_size = 4;
    int m_cells = 0;
    int m_indent = 0;
};

// The first byte of every piece after the first when `line` must fit into
// `width` cells, and how many empty cells those pieces start with.
struct Pieces {
    std::vector<int> starts;
    int indent = 0;
};
[[nodiscard]] Pieces pieces_of(const Line& line, int width);

} // namespace guoi::editor
