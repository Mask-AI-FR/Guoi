// The rows of a difference on screen: the changed lines with a few lines around
// them, and thin rows that stand for the equal lines in between.
#pragma once

#include "git/comparison.hpp"

#include <cstdint>
#include <set>
#include <vector>

namespace guoi::git {

enum class RowKind : std::uint8_t {
    same,
    removed,
    added,
    changed, // side by side: an old line, a new one, or both
    gap,
};

struct Row {
    RowKind kind = RowKind::same;
    int before = -1; // the line in the old text; -1: it has none
    int now = -1;    // the line in the new text
    int hidden = 0;  // a gap: how many lines it stands for, from the two above on
    friend bool operator==(const Row&, const Row&) = default;
};

// One below the other: what was removed, then what came instead. `opened` has
// the old number of a line in each gap that shows everything.
[[nodiscard]] std::vector<Row> rows_of(const Comparison& comparison, const std::set<int>& opened);
// Side by side: each old line beside the new one it became.
[[nodiscard]] std::vector<Row> rows_side_by_side(const Comparison& comparison, const std::set<int>& opened);

[[nodiscard]] bool is_change(const Row& row);
// Where the next or previous change starts, seen from a row. -1: there is none.
[[nodiscard]] int next_change(const std::vector<Row>& rows, int row);
[[nodiscard]] int previous_change(const std::vector<Row>& rows, int row);
// The last row of the change that has this row.
[[nodiscard]] int end_of_change(const std::vector<Row>& rows, int row);
// Finds a changed line again in other rows of the same file: the start of its
// change. -1: it is no change any more.
[[nodiscard]] int find_change(const std::vector<Row>& rows, const Row& line);

} // namespace guoi::git
