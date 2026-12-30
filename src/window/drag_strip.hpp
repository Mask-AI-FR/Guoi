// The invisible strip over the border of two areas. Dragging it changes their
// size, a double click brings the usual size back.
#pragma once

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>

namespace guoi::window {

inline constexpr float kDragStrip = 7;

struct DragStrip {
    std::string key;
    bool upright = true;                 // the border goes from top to bottom
    std::function<void(float at)> drag;  // where the pointer is, in the window
    std::function<void()> usual;
};
// The caller puts it in place; it is kDragStrip thick.
[[nodiscard]] bamboo::Element drag_strip(bamboo::Ui& ui, const DragStrip& strip);

} // namespace guoi::window
