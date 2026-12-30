// The rows of a terminal as things on the screen.
#pragma once

#include "terminal/pane.hpp"

#include <cstdint>
#include <vector>

namespace guoi::terminal {

// What one frame shows. A copy, so that the program can go on meanwhile.
struct Scene {
    std::int64_t first = 0; // number of the top row
    std::vector<Line> rows;
    Caret caret;
    bool full_screen = false;
    // For the scroll bar: all rows there are.
    std::int64_t oldest = 0;
    std::int64_t end = 0;
};
[[nodiscard]] Scene scene_of(Pane& pane);

// Everything in the terminal, in its order from the back to the front.
void draw_scene(const Pane& pane, const Scene& scene, bamboo::Element& surface);

// The moving part of the scroll bar; no width when everything is in view.
[[nodiscard]] bamboo::Rect thumb_of(const Pane& pane, std::int64_t oldest, std::int64_t end, std::int64_t first);

} // namespace guoi::terminal
