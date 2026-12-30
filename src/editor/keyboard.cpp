#include "editor/keyboard.hpp"

#include "editor/find_commands.hpp"
#include "editor/moves.hpp"
#include "editor/snippet_insert.hpp"
#include "editor/typing.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <optional>

namespace guoi::editor {

namespace {

std::optional<Motion> motion_of(int key, bool ctrl) {
    switch (key) {
    case keys::kLeft: return ctrl ? Motion::word_left : Motion::left;
    case keys::kRight: return ctrl ? Motion::word_right : Motion::right;
    case keys::kUp: return Motion::up;
    case keys::kDown: return Motion::down;
    case keys::kPageUp: return Motion::page_up;
    case keys::kPageDown: return Motion::page_down;
    case keys::kHome: return ctrl ? Motion::text_start : Motion::line_start;
    case keys::kEnd: return ctrl ? Motion::text_end : Motion::line_end;
    default: return std::nullopt;
    }
}

// Out of the snippet, then from many cursors to one, then the find bar closes,
// then from a selection to a caret.
bool press_escape(Pane& pane) {
    if (pane.snippet.active()) {
        pane.snippet.stop();
        platform::repaint();
        return true;
    }
    const Cursor last = pane.main_cursor();
    if (pane.document.cursors().size() > 1) {
        pane.act([&] { pane.document.set_cursors({last}); }, Screen::Reveal::exact);
        return true;
    }
    if (pane.find_bar.open) {
        close_find(pane);
        return true;
    }
    if (last.empty()) return false;
    pane.act([&] { pane.document.set_cursors({{last.head, last.head}}); }, Screen::Reveal::exact);
    return true;
}

} // namespace

bool press_key(Pane& pane, int key, int mods) {
    if (pane.owner.before_key && pane.owner.before_key(key, mods)) return true;
    const bool shift = (mods & keys::kShift) != 0;
    const bool ctrl = (mods & keys::kCtrl) != 0;
    if ((mods & (keys::kAlt | keys::kSuper)) != 0) return false;
    if (ctrl && (key == keys::kUp || key == keys::kDown)) {
        const float rows = key == keys::kUp ? -1.0f : 1.0f;
        pane.screen.scroll_y_to(std::max(pane.screen.scroll_y() + rows * pane.screen.sizes().row, 0.0f));
        platform::repaint();
        return true;
    }
    if (const auto motion = motion_of(key, ctrl)) {
        move_carets(pane, *motion, shift);
        return true;
    }
    switch (key) {
    case keys::kEnter: case keys::kNumberPadEnter:
        if (ctrl) return false;
        press_enter(pane);
        return true;
    case keys::kBackspace: press_backspace(pane, ctrl); return true;
    case keys::kDelete: press_delete(pane, ctrl); return true;
    case keys::kTab:
        if (ctrl) return false;
        if (visit_place(pane, shift)) return true;
        shift ? outdent_lines(pane) : press_tab(pane);
        return true;
    case keys::kEscape: return press_escape(pane);
    default: return false;
    }
}

} // namespace guoi::editor
