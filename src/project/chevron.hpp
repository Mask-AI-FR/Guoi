// The small arrow before a row that opens and closes, the same in the tree of
// files and in the results of a search.
#pragma once

#include "look/icons.hpp"
#include "look/tokens.hpp"

#include <bamboo/core/app.hpp>

namespace guoi::project {

// From the edge of a row to its arrow, and to the icon beside that.
inline constexpr float kChevron = 5;
inline constexpr float kBesideChevron = 23;

// `left` counts from the edge of the row, which has to be its parent.
[[nodiscard]] inline bamboo::Element chevron(bool open, float left) {
    bamboo::Element out = bamboo::div().absolute().left(left).top(0).h(bamboo::px(look::kRow)).flex_row().items_center().ignore_pointer();
    return out.child(look::icon(open ? "ChevronDown" : "ChevronRight", 13, look::tokens().text));
}

} // namespace guoi::project
