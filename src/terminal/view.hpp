// One terminal on the screen.
#pragma once

#include "terminal/pane.hpp"

namespace guoi::terminal {

[[nodiscard]] bamboo::Element build_view(Pane& pane, bamboo::Ui& ui, float font_size);

} // namespace guoi::terminal
