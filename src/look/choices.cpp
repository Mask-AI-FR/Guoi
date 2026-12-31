// The two ways to choose: yes or no, and one of a few words.
#include "keys/keys.hpp"
#include "look/control.hpp"
#include "look/keyboard.hpp"
#include "look/widgets.hpp"

#include <algorithm>

namespace guoi::look {

using bamboo::div;
using bamboo::px;

Element check_box(Ui& ui, bool on, std::string_view words, std::function<void(bool)> change) {
    const Tokens& t = tokens();
    const std::string key = control_key("check", words);
    const bool here = shows_keyboard(ui, key);
    Element box = div().flex_row().items_center().justify_center().w(px(17)).h(px(17)).rounded(5).shrink(0);
    box.bg(on ? t.solid : t.slab).border(here ? kFocusBorder : 1, here ? t.here : (on ? t.solid : t.faint));
    if (on) box.child(icon("Checkmark", 12, t.on_solid).shrink(0));
    Element out = div().flex_row().items_center().gap(9).min_h(px(kRow));
    out.child(std::move(box)).child(label(words, t.text));
    make_control(ui, out, key, [on, change = std::move(change)] { change(!on); });
    return out.cursor(bamboo::Cursor::Hand);
}

namespace {

// Where an arrow key leads; -1 for any other key. Up and Left are the same:
// nobody has to think about how the words are laid out.
int place_after(int key, int chosen, int count) {
    switch (key) {
    case keys::kLeft: case keys::kUp: return std::max(0, chosen - 1);
    case keys::kRight: case keys::kDown: return std::min(count - 1, chosen + 1);
    case keys::kHome: return 0;
    case keys::kEnd: return count - 1;
    default: return -1;
    }
}

} // namespace

Element choice(Ui& ui, const std::vector<std::string>& options, int chosen, std::function<void(int)> change) {
    const Tokens& t = tokens();
    const int count = static_cast<int>(options.size());
    const std::string key = control_key("choice", options.empty() ? std::string() : options.front());
    Element out = div().flex_row().items_center().gap(2).p(3 - kFocusBorder).rounded(9).bg(t.raise).shrink(0).key(key).focusable();
    // The hand is for the whole of it: between two words it would flicker.
    out.press_keeps_focus().border(kFocusBorder, shows_keyboard(ui, key) ? t.here : t.raise).cursor(bamboo::Cursor::Hand);
    for (int i = 0; i < count; ++i) {
        const bool on = i == chosen;
        Element one = div().flex_row().items_center().h(px(24)).px(11).rounded(6).shrink(0).press_keeps_focus();
        one.child(label(options[static_cast<std::size_t>(i)], on ? t.text : t.soft));
        if (on) one.bg(t.pick);
        one.on_click([i, on, change] { if (!on) change(i); });
        if (!on) colour_when_hovered(one, bamboo::with_alpha(t.pick, 0.45f));
        out.child(std::move(one));
    }
    out.on_key([chosen, count, change](int pressed, int, int mods) {
        const int next = place_after(pressed, chosen, count);
        if (next < 0 || mods != 0) return false;
        if (next != chosen) change(next);
        return true;
    });
    return out;
}

} // namespace guoi::look
