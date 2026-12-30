// What the status bar says about the open folder and the text on screen.
#pragma once

#include "window/status_bar.hpp"
#include "window/window_state.hpp"

namespace guoi::window {

[[nodiscard]] StatusBar status_now(WindowState& state);

} // namespace guoi::window
