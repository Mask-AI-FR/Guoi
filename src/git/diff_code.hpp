// One line of code in a difference: its colours, and marks behind the words
// that changed.
#pragma once

#include "git/comparison.hpp"

#include <bamboo/core/app.hpp>

#include <cstdint>

namespace guoi::git {

enum class Side : std::uint8_t { before, now }; // the old text or the new one

struct CodeBox { // what all lines have in common
    const Comparison& comparison;
    const Colours* colours = nullptr; // nothing until they are worked out
    float font_size = 12.5f;
    float cell = 0; // one sign
    float row = 0;  // the height of a line
    float lift = 0; // from there down to its letters
    float left = 0; // how far all lines are moved to the left
};

// Takes the room that is there; what is longer is cut off. A line that did not
// change has no marks.
[[nodiscard]] bamboo::Element code_of(const CodeBox& box, Side side, int line, bool changed);

} // namespace guoi::git
