#include "look/tips.hpp"

#include "look/keyboard.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>
#include <bamboo/core/window_extras.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <utility>

namespace guoi::look {

namespace {

using Clock = std::chrono::steady_clock;

constexpr float kDelay = 0.5f;
constexpr auto kStaysWarm = std::chrono::milliseconds(400);
constexpr float kMaxWidth = 320;

struct Tip {
    std::string words;
    bamboo::Rect box;        // what it is about, in window pixels
    int turn = 0;            // tells a timer that its tip is gone
    int presses = 0;         // of the mouse, when the pointer came here
    bool can_click = false;  // or it is part of something that can be clicked
    bool visible = false;
    bool dismissed = false;  // clicked: not again before the pointer comes back
    bool reported = false;   // since the last build, so what it is about is still there
    Clock::time_point hidden_at{};
};

Tip& tip_now() {
    static Tip value;
    return value;
}

// Where the pointer was at the last press, or when a question, a menu or a key
// took over. What comes to lie below it after that was not pointed at: nobody
// wants a tip because a question went away.
struct Rest {
    bamboo::PointerPosition at;
    int presses = 0; // of the mouse, the last time we looked
    bool still = false;
};

Rest& rest_now() {
    static Rest value;
    return value;
}

bool rests_at(const bamboo::PointerPosition& pointer) { return rest_now().still && rest_now().at.x == pointer.x && rest_now().at.y == pointer.y; }

void notice_rest(const bamboo::PointerPosition& pointer) {
    Rest& rest = rest_now();
    const int before = std::exchange(rest.presses, bamboo::pointer_presses());
    if (before != rest.presses) rest.at = pointer, rest.still = true;
    else if (!rests_at(pointer)) rest.still = false;
}

bool same_place(const bamboo::Rect& a, const bamboo::Rect& b) { return a.x == b.x && a.y == b.y && a.w == b.w; }
bool overlap(const bamboo::Rect& a, const bamboo::Rect& b) { return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h; }

bool can_click(const Element& element) {
    const bamboo::Frame& frame = bamboo::detail::frame();
    bamboo::NodeId id = element.id();
    while (id != bamboo::kInvalidNode && !frame.node(id).on_click) id = frame.node(id).parent;
    return id != bamboo::kInvalidNode;
}

// A row or a tab can be clicked too, and is no button that would tell us. The
// tip of a button that is switched off says why it is, so it stays: the click
// that does nothing is what makes people ask.
void notice_press(Tip& tip) {
    const int before = std::exchange(tip.presses, bamboo::pointer_presses());
    if (before == tip.presses || tip.words.empty() || !tip.can_click) return;
    tip.dismissed = true;
    tip.visible = false;
    ++tip.turn;
}

void leave() {
    Tip& tip = tip_now();
    if (tip.visible) {
        tip.hidden_at = Clock::now();
        platform::repaint();
    }
    tip.words.clear();
    tip.visible = false;
    tip.dismissed = false;
    ++tip.turn;
}

// Once the pointer has rested, unless it went on or somebody clicked by then.
void show_later() {
    platform::after(kDelay, [turn = tip_now().turn] {
        Tip& late = tip_now();
        notice_press(late);
        if (late.turn != turn || late.dismissed) return;
        late.visible = true;
        platform::repaint();
    });
}

void arrive(std::string words, const Element& target) {
    Tip& tip = tip_now();
    const bamboo::Rect box = target.rect();
    // Every build of the window reports the pointer again.
    tip.reported = true;
    notice_press(tip);
    tip.can_click = can_click(target);
    if (tip.words == words && same_place(tip.box, box)) return;
    // A pressed button often says something else right after, "Saving" for
    // "Save". The pointer has not left it, so its tip stays away.
    const bool pressed = (tip.dismissed && overlap(tip.box, box)) || (window() && rests_at(window()->pointer_position()));
    // Going along a row of buttons: after the first tip the others come at once.
    const bool warm = !pressed && (tip.visible || Clock::now() - tip.hidden_at < kStaysWarm);
    tip.words = std::move(words);
    tip.box = box;
    tip.dismissed = pressed;
    tip.visible = warm;
    ++tip.turn;
    if (pressed) return;
    if (warm) return platform::repaint();
    show_later();
}

} // namespace

void tip(Ui&, Element& element, std::string words) {
    if (words.empty()) return;
    const Element target = element;
    element.on_hover_enter([target, words = std::move(words)] { arrive(words, target); });
    element.on_hover_leave([] { leave(); });
}

void hide_tip() {
    if (window()) rest_now() = {window()->pointer_position(), bamboo::pointer_presses(), true};
    Tip& tip = tip_now();
    if (tip.words.empty()) return;
    tip.dismissed = true;
    tip.visible = false;
    ++tip.turn;
    platform::repaint();
}

Element tip_view(Ui& ui) {
    notice_rest(ui.pointer_position());
    Tip& tip = tip_now();
    if (tip.words.empty()) return {};
    notice_press(tip);
    // The element can be gone without a word, with the page it was on. Then
    // nobody reported it after the last build, or the pointer is beside it.
    const bamboo::PointerPosition pointer = ui.pointer_position();
    if (!std::exchange(tip.reported, false) || !tip.box.contains(pointer.x, pointer.y)) {
        tip.visible = false;
        tip.dismissed = false;
        tip.words.clear();
        return {};
    }
    if (!tip.visible) return {};
    // It may be gone with this very build, and there may be no other one soon.
    platform::on_window([turn = tip.turn] {
        const Tip& later = tip_now();
        if (later.turn == turn && later.visible && !later.reported) leave();
    });
    const Tokens& t = tokens();
    const std::string seen = text::all_seen(tip.words); // often the name of a file, and a stranger may have given it
    const auto size = bamboo::txt::api::measure(seen, kSmallText, kMaxWidth);
    const float width = std::ceil(size.width) + 18;
    const float height = std::ceil(size.height) + 10;
    const float left = std::clamp(pointer.x - 12, 6.0f, std::max(6.0f, ui.width() - width - 6));
    const bool fits_below = tip.box.y + tip.box.h + 6 + height < ui.height() - 4;
    const float top = fits_below ? tip.box.y + tip.box.h + 6 : std::max(4.0f, tip.box.y - height - 6);
    Element out = bamboo::div().absolute().left(left).top(top).w(bamboo::px(width)).h(bamboo::px(height)).ignore_pointer();
    out.flex_row().items_center().justify_center().rounded(6).bg(t.lift).border(1, t.edge);
    out.shadow_stack({bamboo::ShadowLayer{0, 4, 12, 0, bamboo::with_alpha(t.shadow, shade() == Shade::dark ? 0.4f : 0.1f)}});
    Element words = bamboo::text(seen).text_size(kSmallText).text_color(t.text).text_selectable(false);
    // Its own width: left to itself, wrapped text takes all the room there is.
    words.text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).w(bamboo::px(std::ceil(size.width) + 1)).shrink(0).ignore_pointer();
    out.child(words);
    return out;
}

} // namespace guoi::look
