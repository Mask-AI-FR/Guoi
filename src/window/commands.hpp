// Everything one can do in the window, once: menus, shortcuts and the list of
// commands all take it from here.
#pragma once

#include "keys/keys.hpp"
#include "window/window_state.hpp"

#include <bamboo/core/keyboard.hpp>

#include <vector>

namespace guoi::window {

// Those of the window and of the page on screen, with the user's own keys.
[[nodiscard]] std::vector<keys::Command> commands_now(WindowState& state);
// The same with the keys they came with, for the page where one chooses others.
[[nodiscard]] std::vector<keys::Command> commands_with_usual_keys(WindowState& state, Page* page);

// Every key press comes here first. Handled when it means a command.
[[nodiscard]] bamboo::KeyResult key_pressed(WindowState& state, const bamboo::GlobalKeyEvent& event);

} // namespace guoi::window
