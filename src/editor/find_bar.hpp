// The bar at the top right of the code: words to look for, what to put in
// their place, and how many there are.
#pragma once

#include <bamboo/ui/element.hpp>

namespace guoi::editor {

struct Pane;

// Adds it to `frame`, which begins where the code does. Nothing while it is closed.
void draw_find_bar(Pane& pane, bamboo::Element& frame);
// How much of the code it covers at the top. 0 while it is closed.
[[nodiscard]] float find_bar_height(const Pane& pane);

} // namespace guoi::editor
