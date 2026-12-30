#include "look/control.hpp"

#include "keys/keys.hpp"
#include "look/keyboard.hpp"
#include "look/tips.hpp"

#include <unordered_map>

namespace guoi::look {

namespace {

struct Names {
    std::uint32_t build = 0;
    std::unordered_map<std::string, int> used;
};

// The keyboard follows the pointer from one control to another, as people
// know it, but never leaves the text because of a click on a button.
void follow_click(bamboo::Ui& ui, const std::string& key) {
    hide_tip();
    if (!is_control(ui.focused_surface_key())) return;
    lead_by_keys(false);
    ui.request_focus(key);
}

} // namespace

std::string control_key(std::string_view kind, std::string_view name) {
    static Names names;
    const std::uint32_t build = bamboo::detail::frame().generation();
    if (names.build != build) names = {build, {}};
    std::string key = "look/" + std::string(kind) + "/" + std::string(name);
    const int before = names.used[key]++;
    return before == 0 ? key : key + " " + std::to_string(before + 1);
}

void make_control(bamboo::Ui& ui, bamboo::Element& element, const std::string& key, std::function<void()> press) {
    element.key(key).focusable().press_keeps_focus().dim_while_pressed();
    element.on_click([&ui, key, press] {
        follow_click(ui, key);
        press();
    });
    element.on_key([press](int pressed, int action, int mods) {
        const bool is_press = pressed == keys::kEnter || pressed == keys::kNumberPadEnter || pressed == ' ';
        if (!is_press || mods != 0) return false;
        // Holding the key down must not press the button again and again.
        if (action == static_cast<int>(bamboo::KeyAction::Press)) {
            hide_tip();
            press();
        }
        return true;
    });
    element.on_char([](unsigned int sign) { return sign == ' '; });
}

bool shows_keyboard(const bamboo::Ui& ui, std::string_view key) { return led_by_keys() && ui.surface_focused(key); }

void colour_when_hovered(bamboo::Element& element, Color colour) {
    bamboo::Style style = element.style();
    style.bg = colour;
    element.hover_style(style);
}

} // namespace guoi::look
