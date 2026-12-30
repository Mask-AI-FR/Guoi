// Signs that programs draw tables, bars and small pictures with. A font would
// leave gaps between two rows, so they are made of rectangles that fill the
// whole cell.
#pragma once

#include <bamboo/core/frame.hpp>

#include <vector>

namespace guoi::terminal {

struct Pen {
    bamboo::Rect cell;
    float pixel = 1; // one dot of the screen; `cell` begins and ends on one
    float thin = 1;  // width of a thin line, some whole dots
    bamboo::Color colour;
};
// False for all signs that the font has to draw.
bool draw_box_sign(char32_t sign, const Pen& pen, std::vector<bamboo::RectPaint>& out);

} // namespace guoi::terminal
