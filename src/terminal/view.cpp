#include "terminal/view.hpp"

#include "look/tokens.hpp"
#include "platform/tasks.hpp"
#include "terminal/actions.hpp"
#include "terminal/drawing.hpp"
#include "terminal/input.hpp"
#include "terminal/link_actions.hpp"

#include <bamboo/ime/ImeService.hpp>

#include <string_view>
#include <utility>

namespace guoi::terminal {

using bamboo::div;
using bamboo::Element;
using bamboo::px;

namespace {

void type_words(Pane& pane, std::string_view words) {
    for (std::size_t at = 0; at < words.size();) {
        const auto first = static_cast<unsigned char>(words[at]);
        const std::size_t length = first < 0x80 ? 1 : first < 0xE0 ? 2 : first < 0xF0 ? 3 : 4;
        char32_t sign = length == 1 ? first : first & (0x7F >> length);
        for (std::size_t i = 1; i < length && at + i < words.size(); ++i) sign = (sign << 6) | (static_cast<unsigned char>(words[at + i]) & 0x3F);
        type_sign(pane, sign);
        at += length;
    }
}

void listen_to_input_method(Pane& pane, Element& surface) {
    surface.ime_enabled();
    surface.on_ime_commit(pane.callback([](Pane& own, std::string_view words) { type_words(own, words); }));
    surface.on_ime_reset(pane.callback([](Pane&) { platform::repaint(); }));
    // It hands its answer back through references, which callback() would copy.
    surface.on_ime_cursor_rect([weak = pane.weak_from_this()](float& x, float& y, float& w, float& h) {
        const auto own = weak.lock();
        if (!own || !own->session) return false;
        const Session::Turn screen(*own->session);
        const Caret caret = screen->caret();
        x = own->area.x + own->x_of(caret.cell);
        y = own->area.y + own->y_of(caret.row, own->first_shown(*screen));
        w = 1;
        h = own->sizes.row;
        return true;
    });
}

void listen(Pane& pane, Element& surface) {
    surface.on_layout(pane.callback([](Pane& own, bamboo::Rect area) { own.set_area(area); }));
    surface.on_key(pane.callback([](Pane& own, int key, int, int mods) { return press_key(own, key, mods); }));
    surface.on_char(pane.callback([](Pane& own, unsigned sign) {
        type_sign(own, static_cast<char32_t>(sign));
        return true;
    }));
    surface.on_pointer_down(pane.callback([](Pane& own, float x, float y) { press_pointer(own, x, y); }));
    surface.on_pointer_move(pane.callback([](Pane& own, float x, float y) { move_pointer(own, x, y); }));
    surface.on_pointer_up(pane.callback([](Pane& own, float, float) { release_pointer(own); }));
    surface.on_pointer_button(pane.callback([](Pane& own, int button, int action, int, float x, float y) { return press_other_button(own, {button, action == 1, x, y}); }));
    surface.on_right_click(pane.callback([](Pane& own, float x, float y) { open_menu_at(own, x, y); }));
    surface.on_wheel(pane.callback([](Pane& own, float, float turned) { return turn_wheel(own, turned); }));
    surface.on_hover_move(pane.callback([](Pane& own, float x, float y) { hover(own, x, y); }));
    surface.on_hover_leave(pane.callback([](Pane& own) { drop_link(own); }));
    listen_to_input_method(pane, surface);
}

// Programs may want to know whether somebody looks: vim reads changed files again.
void follow_focus(Pane& pane) {
    const bool now = pane.ui->surface_focused(pane.key);
    if (std::exchange(pane.has_focus, now) == now || !pane.session) return;
    Session::Turn(*pane.session)->focus(now);
}

} // namespace

Element build_view(Pane& pane, bamboo::Ui& ui, float font_size) {
    pane.measure(ui, font_size);
    if (std::exchange(pane.wants_focus, false)) ui.request_focus(pane.key);
    follow_focus(pane);
    Element out = div().flex_col().grow(1).shrink(1).min_w(px(0)).min_h(px(0)).full_width().clip().bg(look::tokens().slab);
    out.key(pane.key).focusable().cursor(pane.link.works() ? bamboo::Cursor::Hand : bamboo::Cursor::IBeam);
    listen(pane, out);
    if (pane.area.w > 0) draw_scene(pane, scene_of(pane), out);
    return out;
}

} // namespace guoi::terminal
