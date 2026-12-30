// Draws the rows of a difference. Only those on screen are built, so a change
// of a hundred thousand lines scrolls like a small one.
#pragma once

#include "git/comparison.hpp"
#include "git/diff_rows.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <vector>

namespace guoi::git {

struct DiffLines {
    const Comparison& comparison;
    const Colours* colours = nullptr; // nothing until they are worked out
    const std::vector<Row>& rows;
    bool side_by_side = false; // the rows are those of rows_side_by_side()
    std::string key;           // of the scrolled area
    float font_size = 12.5f;
    float width = 0;           // of the area, from the last frame
    float height = 0;
    int current = -1; // the first row of the change the keys stand at
    std::function<void(int line)> go_to; // empty: there is no file to go to
    std::function<void(const Row& gap)> open_gap;
};

[[nodiscard]] bamboo::Element diff_lines(bamboo::Ui& ui, const DiffLines& lines);
// Moves long lines to the left (more than 0) or back, as far as there is more
// to see. The numbers stay. False when everything fits.
bool move_sideways(bamboo::Ui& ui, const DiffLines& lines, float by);

[[nodiscard]] float diff_row_height(float font_size);
inline constexpr float kDiffTop = 4;     // free space above the first row
inline constexpr float kDiffBottom = 12; // and below the last one

} // namespace guoi::git
