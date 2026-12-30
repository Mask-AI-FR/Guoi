// Where the keyboard is, and how it moves between the controls of the window.
// Only the widgets of this folder use it; others have next_control().
#pragma once

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <string_view>

namespace guoi::look {

// Menus, questions and messages open without a Ui at hand. overlays() tells
// where they appear; nothing before the first build.
void set_window(bamboo::Ui& ui);
// It is gone: what comes late (the end of a message) must not ask it any more.
void forget_window();
[[nodiscard]] bamboo::Ui* window();

// Remembers who has the keyboard, for the time a menu or a question needs it.
// Asked twice, the first answer stays: a menu may open a question.
void hold_keyboard();
void give_keyboard_back();
// For what lies over the window and has the letters for itself, at every build. A
// file that is read at last takes the keyboard, and a question that closes gives
// it to the code: then `take` puts it back, and they get it when this closes.
void keep_keyboard(bamboo::Ui& ui, std::string_view own, const std::function<void()>& take);
// The window was built again: a keyboard given back has arrived.
void keyboard_arrived();

// Moves on to the next control inside the element named `area`, or in the
// whole window when it is empty.
void move_keyboard(bamboo::Ui& ui, std::string_view area, bool back);

// Tells whether the keyboard is led by keys (true) or the pointer (false).
void lead_by_keys(bool keys);
[[nodiscard]] bool led_by_keys();

// True for the controls of this folder, which leave Tab to move_keyboard().
[[nodiscard]] bool is_control(std::string_view key);

} // namespace guoi::look
