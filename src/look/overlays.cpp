// Everything that lies over the window, and the keys it needs before all others.
#include "keys/keys.hpp"
#include "look/fields.hpp"
#include "look/keyboard.hpp"
#include "look/menu.hpp"
#include "look/messages.hpp"
#include "look/question.hpp"
#include "look/tips.hpp"
#include "look/widgets.hpp"

namespace guoi::look {

namespace {

// Layers, from the highest one others use upwards.
constexpr int kQuestionLayer = 1000;
constexpr int kMenuLayer = 1010;
constexpr int kMessageLayer = 1020;
constexpr int kTipLayer = 1030;

constexpr bamboo::KeyResult kUsed{.handled = true, .suppress_text = true};
constexpr bamboo::KeyResult kNotUsed{};

// Tab belongs to the controls and the text fields. A surface with a keyboard
// of its own (the code, a terminal, a tree) decides for itself.
bool tab_is_ours(const Ui& ui) {
    if (question_open()) return true;
    const std::string_view surface = ui.focused_surface_key();
    return surface.empty() || is_control(surface);
}

struct Taker {
    std::string place;
    std::function<void(const bamboo::GlobalKeyEvent&)> got;
};

Taker& taker() {
    static Taker value;
    return value;
}

// False when what asked for the keys has left the screen in the meantime.
bool taken(Ui& ui, const bamboo::GlobalKeyEvent& event) {
    if (!taker().got) return false;
    if (!ui.find(taker().place).valid()) {
        stop_taking_keys();
        return false;
    }
    const auto got = taker().got; // it may end the taking
    got(event);
    return true;
}

bamboo::KeyResult key_pressed(Ui& ui, const bamboo::GlobalKeyEvent& event) {
    hide_tip();
    if (taken(ui, event)) return kUsed;
    if (menu_open()) {
        key_in_menu(event.key, event.label);
        return kUsed;
    }
    if (question_open() && event.pressed() && key_in_question(ui, event.key, event.mods)) return kUsed;
    if (key_in_field(ui, event.key, event.mods)) return kUsed;
    const bool plain = (event.mods & ~keys::kShift) == 0;
    if (event.key != keys::kTab || !plain || !tab_is_ours(ui)) return kNotUsed;
    move_keyboard(ui, question_open() ? kQuestionArea : std::string_view(), event.shift());
    return kUsed;
}

// Once per window. The window itself remembers it: a test makes several, one
// after the other, and a new one can live at the address of an old one.
void listen(Ui& ui) {
    set_window(ui);
    if (ui.state().get_bool("look/listens")) return;
    ui.state().set_bool("look/listens", true);
    ui.add_global_key_handler([&ui](const bamboo::GlobalKeyEvent& event) { return key_pressed(ui, event); });
}

} // namespace

bool overlay_open() { return menu_open() || question_open() || (taker().got && window() && window()->find(taker().place).valid()); }

void take_keys(std::string place, std::function<void(const bamboo::GlobalKeyEvent&)> got) { taker() = {std::move(place), std::move(got)}; }
void stop_taking_keys() { taker() = {}; }

void close_overlays() {
    close_menu();
    close_question();
    close_messages();
    stop_taking_keys();
    hide_tip();
}

Element overlays(Ui& ui) {
    listen(ui);
    // It takes no room itself; its children place themselves in the window.
    Element out = bamboo::div().absolute().left(0).top(0).w(bamboo::px(0)).h(bamboo::px(0));
    if (question_open()) out.child(question_view(ui).index(kQuestionLayer));
    if (menu_open()) {
        if (Element menu = menu_view(ui); menu.valid()) out.child(menu.index(kMenuLayer));
    }
    if (Element messages = messages_view(ui); messages.valid()) out.child(messages.index(kMessageLayer));
    if (Element tip = tip_view(ui); tip.valid()) out.child(tip.index(kTipLayer));
    // Last: a question that opened in this build still has to know that the
    // keyboard was on its way back to somebody else.
    keyboard_arrived();
    return out;
}

} // namespace guoi::look
