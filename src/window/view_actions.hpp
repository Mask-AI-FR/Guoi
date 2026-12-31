// Small things one can do with what is on screen: move the keyboard, show and
// hide parts, change sizes and colours.
#pragma once

#include "settings/settings.hpp"
#include "window/window_state.hpp"

namespace guoi::window {

void focus_page(WindowState& state);
void step_tab(WindowState& state, int by);
void close_other_tabs(WindowState& state, int tab);

void toggle_side(WindowState& state);
// One of the four views, with the keyboard where one goes on: in the tree, in
// the field of the search, in the message about the changes.
void show_side(WindowState& state, SideView view);
// Shows the terminal and gives it the keyboard; hides it when it had that.
void toggle_terminal(WindowState& state);
void new_terminal(WindowState& state);
// Both start with the words that are selected in the text.
void search_everywhere(WindowState& state);
void replace_everywhere(WindowState& state);
void show_changes(WindowState& state);

void zoom(WindowState& state, int steps); // 0: back to the usual size
void switch_colours();
void choose_theme(WindowState& state);
void use_chosen_colours();
// Colours and sizes as the settings say. Call it once for a window.
void follow_settings(WindowState& state);

} // namespace guoi::window
