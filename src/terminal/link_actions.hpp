// Finds out where a link leads, and goes there.
#pragma once

#include "terminal/pane.hpp"

#include <functional>

namespace guoi::terminal {

// Calls `then` with the link at a place of the terminal, or with nothing. Files
// are looked for on a helper thread first.
void with_link_at(Pane& pane, float x, float y, std::function<void(const LinkState&)> then);
void open_link(Pane& pane, const LinkState& link);

// The pointer moved, or a key was pressed: shows the link while Ctrl is held.
void follow_link(Pane& pane, float x, float y);
void drop_link(Pane& pane);

} // namespace guoi::terminal
