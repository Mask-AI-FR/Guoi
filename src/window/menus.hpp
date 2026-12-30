// The menus of the window: the folder's name, a tab, the code, Run, the status
// bar, and the lists that open in the palette.
#pragma once

#include "window/window_state.hpp"

namespace guoi::window {

void open_folder_menu(WindowState& state, float x, float y);
void open_code_menu(WindowState& state, float x, float y);
void open_tab_menu(WindowState& state, int tab, float x, float y);
void open_run_menu(WindowState& state); // where the arrow beside Run opens it
void show_branches(WindowState& state); // above the name of the branch

void choose_language(WindowState& state);
void choose_earlier_folder(WindowState& state);
void say_about();

} // namespace guoi::window
