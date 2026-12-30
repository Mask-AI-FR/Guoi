#include "terminal/input.hpp"

#include "keys/keys.hpp"
#include "platform/tasks.hpp"
#include "terminal/actions.hpp"
#include "terminal/link_actions.hpp"

#include <algorithm>
#include <span>

namespace guoi::terminal {

namespace {

constexpr int kFirstModifier = 340; // Shift, Ctrl, Alt and Super themselves
constexpr int kLastModifier = 347;

constexpr int kCtrlShift = keys::kCtrl | keys::kShift;

struct OwnKey {
    int key;
    int mods;
    void (*press)(Pane& pane);
};

// Keys that Guoi keeps for itself. Programs can not tell most of them from
// others anyway, so nobody misses them.
constexpr OwnKey kOwnKeys[] = {
    {'C', kCtrlShift, copy},
    {'V', kCtrlShift, paste},
    {'A', kCtrlShift, select_all},
    {'K', kCtrlShift, clear},
    {keys::kInsert, keys::kShift, paste},
    {keys::kInsert, keys::kCtrl, copy},
};

int rows_of_a_page(const Pane& pane) { return std::max(pane.size_that_fits().rows - 1, 1); }

// To look back at older rows, all with Shift.
constexpr OwnKey kLookBackKeys[] = {
    {keys::kPageUp, keys::kShift, [](Pane& pane) { pane.scroll_by(-rows_of_a_page(pane)); }},
    {keys::kPageDown, keys::kShift, [](Pane& pane) { pane.scroll_by(rows_of_a_page(pane)); }},
    {keys::kHome, keys::kShift, [](Pane& pane) { pane.scroll_to(0); }},
    {keys::kEnd, keys::kShift, [](Pane& pane) { pane.to_the_end(); }},
};

bool press_one_of(std::span<const OwnKey> all, Pane& pane, int key, int mods) {
    const auto found = std::ranges::find_if(all, [&](const OwnKey& own) { return own.key == key && own.mods == mods; });
    if (found == all.end()) return false;
    found->press(pane);
    return true;
}

bool press_own_key(Pane& pane, int key, int mods) {
    if (press_one_of(kOwnKeys, pane, key, mods)) return true;
    // There is nothing to look back at while a program fills the screen.
    return mods == keys::kShift && !Session::Turn(*pane.session)->full_screen() && press_one_of(kLookBackKeys, pane, key, mods);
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
