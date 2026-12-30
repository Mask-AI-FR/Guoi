// The surface of everything that floats over the window: menus, questions,
// messages. One edge, one shadow. Only the widgets of this folder use it.
#pragma once

#include <bamboo/ui/element.hpp>

namespace guoi::look {

// A box with edge and shadow. Presses stay inside.
[[nodiscard]] bamboo::Element floating_box(float width, float corner);
// Catches every press beside the thing that is open, so that it closes that
// thing and does nothing else.
[[nodiscard]] bamboo::Element catcher(float width, float height);

} // namespace guoi::look
