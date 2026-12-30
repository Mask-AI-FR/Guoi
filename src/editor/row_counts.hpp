// How many screen rows each line takes, for files of any length: "where does
// line n start" and "which line is in row n" need a few steps, and a change in
// one line touches only its neighbours.
#pragma once

#include <vector>

namespace guoi::editor {

class RowCounts {
public:
    void assign(const std::vector<int>& counts);
    void clear() { m_blocks.clear(); m_stale = true; }
    [[nodiscard]] bool empty() const { return m_blocks.empty(); }

    // Puts `counts` in place of `removed` lines from `first` on.
    void replace(int first, int removed, const std::vector<int>& counts);

    // Rows of all lines before `line`; of the whole text for the line after the last.
    [[nodiscard]] int before(int line) const;
    [[nodiscard]] int of(int line) const;
    struct Place {
        int line = 0;
        int piece = 0; // 0 = the first row of the line
    };
    [[nodiscard]] Place at(int row) const;

private:
    struct Block {
        std::vector<int> counts;
        int rows = 0;
    };
    [[nodiscard]] std::size_t block_of_line(int line) const;
    void refresh() const;
    void split(std::size_t block);

    std::vector<Block> m_blocks;
    // Lines and rows before each block. Made again after a change, on demand.
    mutable std::vector<int> m_lines_before;
    mutable std::vector<int> m_rows_before;
    mutable bool m_stale = true;
};

} // namespace guoi::editor
