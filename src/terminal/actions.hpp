// What a person can do with a terminal besides typing: the menu, the keys and
// the commands of the window all end here.
#pragma once

#include "terminal/pane.hpp"

namespace guoi::terminal {

void copy(Pane& pane);
// Asks first when there are several lines: a shell could run each at once.
void paste(Pane& pane);
// What the mouse selected last, here or in another program, is pasted with the
// middle button, as everywhere on Linux. It is not what was copied.
void offer_selection(Pane& pane);
void paste_selection(Pane& pane);
void select_all(Pane& pane);
void clear(Pane& pane);
// `x` and `y` in the terminal; the menu belongs to what is there.
void open_menu_at(Pane& pane, float x, float y);

} // namespace guoi::terminal
