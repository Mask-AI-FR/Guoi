// What a person can do with a terminal besides typing: the menu, the keys and
// the commands of the window all end here.
#pragma once

#include "terminal/pane.hpp"

namespace guoi::terminal {

void copy(Pane& pane);
// Asks first when there are several lines: a shell could run each at once.
void paste(Pane& pane);
void select_all(Pane& pane);
void clear(Pane& pane);
// `x` and `y` in the terminal; the menu belongs to what is there.
void open_menu_at(Pane& pane, float x, float y);

} // namespace guoi::terminal
