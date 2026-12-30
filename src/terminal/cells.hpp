// Between the cells of libvterm and the rows of this module.
#pragma once

#include "terminal/line.hpp"

#include <bamboo/components/terminal/vterm.h>

namespace guoi::terminal {

// Adds `cell` to the end of `line`.
void add_cell(Line& line, const VTermScreenCell& cell);
// Nothing was ever written there.
[[nodiscard]] bool is_empty(const VTermScreenCell& cell);

struct UsualColours {
    VTermColor letters;
    VTermColor behind;
};
// Fills `columns` cells with the row, and with empty cells behind it.
void to_cells(const Line& line, const UsualColours& usual, int columns, VTermScreenCell* cells);

} // namespace guoi::terminal
