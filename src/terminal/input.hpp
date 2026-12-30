// Keys and the mouse in a terminal: some are for Guoi, all others for the program.
#pragma once

#include "terminal/pane.hpp"

namespace guoi::terminal {

// False for keys that write a sign, which comes by itself.
bool press_key(Pane& pane, int key, int mods);
void type_sign(Pane& pane, char32_t sign);

// `x` and `y` in the terminal.
void press_pointer(Pane& pane, float x, float y);
void move_pointer(Pane& pane, float x, float y);
void release_pointer(Pane& pane);
void hover(Pane& pane, float x, float y);
// The right button, the middle one and more. False: Guoi's own menu opens.
bool press_other_button(Pane& pane, int button, bool down, float x, float y);
// `turned` is above 0 when it turns away from the hand.
bool turn_wheel(Pane& pane, float turned);

} // namespace guoi::terminal
