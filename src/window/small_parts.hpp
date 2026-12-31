// Small parts of the screen that only the window itself needs.
#pragma once

#include "look/widgets.hpp"

#include <bamboo/core/window_extras.hpp>

namespace guoi::window {

// Then it has no round corners and no thin line around it.
[[nodiscard]] inline bool fills_the_screen(const bamboo::Ui& ui) { return ui.window_is_maximized() || bamboo::is_fullscreen(ui); }

// A lighter background while the pointer is over something that can be clicked.
// Call it last: it takes over everything set so far.
inline bamboo::Element& hover_colour(bamboo::Element& element, bamboo::Color colour) {
    bamboo::Style hovered = element.style();
    hovered.bg = colour;
    return element.hover_style(hovered);
}

} // namespace guoi::window
