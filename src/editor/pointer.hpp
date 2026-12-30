// The mouse on the code: placing carets, selecting, folding, scrolling sideways.
#pragma once

#include "editor/document.hpp"

#include <bamboo/ui/element.hpp>

#include <vector>

namespace guoi::editor {

struct Pane;

struct PointerState {
    enum class Drag { none, letters, words, lines, sideways };
    Drag drag = Drag::none;
    std::size_t from = 0; // what the press itself selected
    std::size_t to = 0;
    std::vector<Cursor> others; // stay as they are while a new one is drawn
    float x = 0;
    float y = 0;
    int clicks = 0;
    double click_time = 0;
    float click_x = 0;
    float click_y = 0;
    float grab = 0;   // where on its bar the sideways thumb was taken
    int turn = 0;     // goes up with every press: an old timer stops then
};

// All places are inside the code area.
void press_pointer(Pane& pane, float x, float y);
void move_pointer(Pane& pane, float x, float y);
void release_pointer(Pane& pane);
void press_right(Pane& pane, float x, float y);
void press_middle(Pane& pane, float x, float y);
[[nodiscard]] bool turn_wheel(Pane& pane, float dx, float dy);

// The thin bar at the bottom while some line is wider than the window. Empty
// when all fits.
[[nodiscard]] bamboo::Rect sideways_thumb(const Pane& pane);

} // namespace guoi::editor
