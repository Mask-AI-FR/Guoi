#include "terminal/input.hpp"

#include "keys/keys.hpp"
#include "platform/tasks.hpp"
#include "terminal/actions.hpp"
#include "terminal/link_actions.hpp"

#include <algorithm>

namespace guoi::terminal {

namespace {

constexpr int kFirstModifier = 340; // Shift, Ctrl, Alt and Super themselves
constexpr int kLastModifier = 347;

// Keys that Guoi keeps for itself. Programs can not tell most of them from
// others anyway, so nobody misses them.
bool press_own_key(Pane& pane, int key, int mods) {
    const bool shift_only = mods == keys::kShift;
    if (mods == (keys::kCtrl | keys::kShift)) {
        if (key == 'C') return copy(pane), true;
        if (key == 'V') return paste(pane), true;
        if (key == 'A') return select_all(pane), true;
        if (key == 'K') return clear(pane), true;
    }
    if (key == keys::kInsert && shift_only) return paste(pane), true;
    if (key == keys::kInsert && mods == keys::kCtrl) return copy(pane), true;
    if (!shift_only || Session::Turn(*pane.session)->full_screen()) return false;
    const int page = std::max(pane.size_that_fits().rows - 1, 1);
    if (key == keys::kPageUp) return pane.scroll_by(-page), true;
    if (key == keys::kPageDown) return pane.scroll_by(page), true;
    if (key == keys::kHome) return pane.scroll_to(0), true;
    if (key == keys::kEnd) return pane.to_the_end(), true;
    return false;
}

// Ctrl and Alt with a letter or a sign: those come only as a key.
bool press_sign_key(Pane& pane, int key, int mods) {
    if ((mods & (keys::kCtrl | keys::kAlt)) == 0 || key < ' ' || key > '~') return false;
    const bool capital = (mods & keys::kShift) != 0 && (mods & keys::kCtrl) == 0;
    const char32_t sign = key >= 'A' && key <= 'Z' && !capital ? static_cast<char32_t>(key - 'A' + 'a') : static_cast<char32_t>(key);
    Session::Turn(*pane.session)->sign(sign, mods);
    return true;
}

// What was typed is for the program: whoever scrolled back wants to see it now.
void after_typing(Pane& pane) {
    pane.selection.clear();
    pane.to_the_end();
    platform::repaint();
}

} // namespace

bool press_key(Pane& pane, int key, int mods) {
    if (!pane.session || (mods & keys::kSuper) != 0) return false;
    if (key >= kFirstModifier && key <= kLastModifier) {
        hover(pane, pane.pointer.x, pane.pointer.y); // Ctrl shows the link under the pointer
        return false;
    }
    if (press_own_key(pane, key, mods)) return true;
    if (!pane.running()) return false;
    bool taken = Session::Turn(*pane.session)->key(key, mods);
    if (!taken) taken = press_sign_key(pane, key, mods);
    if (taken) after_typing(pane);
    return taken;
}

void type_sign(Pane& pane, char32_t sign) {
    if (!pane.running()) return;
    Session::Turn(*pane.session)->sign(sign, 0);
    after_typing(pane);
}

} // namespace guoi::terminal
