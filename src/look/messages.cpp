#include "look/messages.hpp"

#include "look/control.hpp"
#include "look/floating.hpp"
#include "look/keyboard.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace guoi::look {

using bamboo::div;
using bamboo::px;

namespace {

constexpr float kStays = 4;        // seconds
constexpr float kLonger = 8; // a problem or a button: there is more to read and to think about
constexpr float kLookAgain = 1;
constexpr std::size_t kMost = 4;
constexpr float kWords = 290;

struct Message {
    int id = 0;
    std::string words;
    bool problem = false;
    std::string action;
    std::function<void()> run;
    float stays = 0;    // seconds, from when it is on the screen
    bool drawn = false;
    int turn = 0; // tells an older timer that it no longer counts
    bamboo::Rect box;
};

struct Shown {
    std::vector<Message> messages;
    int last_id = 0;
};

Shown& shown() {
    static Shown value;
    return value;
}

Message* find(int id) {
    const auto found = std::ranges::find(shown().messages, id, &Message::id);
    return found == shown().messages.end() ? nullptr : &*found;
}

void take_away(int id) {
    std::erase_if(shown().messages, [id](const Message& message) { return message.id == id; });
    platform::repaint();
}

// Somebody who rests the pointer on a message is reading it.
bool being_read(const Message& message) {
    if (!window()) return false;
    const bamboo::PointerPosition at = window()->pointer_position();
    return at.inside && message.box.contains(at.x, at.y);
}

void leave_after(float seconds, int id, int turn) {
    platform::after(seconds, [id, turn] {
        const Message* message = find(id);
        if (!message || message->turn != turn) return;
        being_read(*message) ? leave_after(kLookAgain, id, turn) : take_away(id);
    });
}

Element close_cross(int id) {
    Element out = div().flex_row().items_center().justify_center().w(px(20)).h(px(20)).rounded(5).shrink(0);
    out.child(icon("Cancel", 12, tokens().soft)).press_keeps_focus();
    out.on_click([id] { take_away(id); }).cursor(bamboo::Cursor::Hand);
    colour_when_hovered(out, tokens().pick);
    return out;
}

Element message_view(Ui& ui, const Message& message) {
    const Tokens& t = tokens();
    const auto size = bamboo::txt::api::measure(text::all_seen(message.words), kTextSize, kWords);
    const float width = std::min(kWords, std::ceil(size.width) + 1);
    Element words = label(message.words, t.text).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.4f).w(px(width)).shrink(0);
    Element out = floating_box(0, 10).w(bamboo::fit_length()).flex_row().items_start().gap(8).pl(12).pr(7).py(8);
    if (message.problem) out.child(div().pt(1).shrink(0).child(icon("AlertTriangle", 15, t.warning)));
    out.child(std::move(words));
    if (!message.action.empty()) {
        const auto press = [id = message.id, run = message.run] {
            take_away(id);
            if (run) run();
        };
        out.child(div().my(-3).shrink(0).child(button(ui, {.words = message.action, .click = press, .small = true, .raised = true})));
    }
    out.child(close_cross(message.id));
    out.on_layout([id = message.id](bamboo::Rect box) {
        if (Message* shown_one = find(id)) shown_one->box = box;
    });
    return out;
}

} // namespace

void say(std::string words, bool problem) { say_with_action(std::move(words), problem, {}, {}); }

void say_with_action(std::string words, bool problem, std::string action, std::function<void()> run) {
    if (words.empty()) return;
    std::vector<Message>& messages = shown().messages;
    // Saying the same twice shows it once, for longer.
    int turn = 0;
    const auto same = std::ranges::find(messages, words, &Message::words);
    if (same != messages.end()) {
        turn = same->turn + 1;
        messages.erase(same);
    }
    if (messages.size() == kMost) messages.erase(messages.begin());
    const int id = ++shown().last_id;
    const float stays = problem || !action.empty() ? kLonger : kStays;
    messages.push_back({.id = id, .words = std::move(words), .problem = problem, .action = std::move(action), .run = std::move(run), .stays = stays, .turn = turn});
    platform::repaint();
}

void close_messages() {
    if (shown().messages.empty()) return;
    shown().messages.clear();
    platform::repaint();
}

Element messages_view(Ui& ui) {
    if (shown().messages.empty()) return {};
    Element stack = div().absolute().right(14).bottom(kStatusBar + 12).flex_col().items_end().gap(8);
    for (Message& message : shown().messages) {
        // Its time begins here and not in say(): what is wrong in settings.json is
        // said before there is a window, and nobody would ever see it.
        if (!std::exchange(message.drawn, true)) leave_after(message.stays, message.id, message.turn);
        stack.child(message_view(ui, message));
    }
    // A point in the corner of the window, so the messages grow up and to the left.
    Element corner = div().absolute().left(ui.width()).top(ui.height()).w(px(0)).h(px(0));
    return corner.child(std::move(stack));
}

} // namespace guoi::look
