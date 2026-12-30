#include "window/drag_strip.hpp"

namespace guoi::window {

bamboo::Element drag_strip(bamboo::Ui& ui, const DragStrip& strip) {
    bamboo::Element out = bamboo::div().absolute().key(strip.key).allow_overlap();
    if (strip.upright) out.w(bamboo::px(kDragStrip)).cursor(bamboo::Cursor::ResizeH);
    else out.h(bamboo::px(kDragStrip)).cursor(bamboo::Cursor::ResizeV);
    // The number bamboui hands over stops at the edges of the strip itself, so
    // the place comes from the pointer.
    out.on_drag([&ui, upright = strip.upright, drag = strip.drag](float) {
        const bamboo::PointerPosition pointer = ui.pointer_position();
        drag(upright ? pointer.x : pointer.y);
    });
    out.on_double_click(strip.usual);
    return out;
}

} // namespace guoi::window
