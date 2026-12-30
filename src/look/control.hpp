// What every control shares: a name that lasts from one build of the view to
// the next, one answer to pointer and keyboard, and the border that shows
// where the keyboard is. Only the widgets of this folder use it.
#pragma once

#include "look/tokens.hpp"

#include <bamboo/core/app.hpp>

#include <functional>
#include <string>
#include <string_view>

namespace guoi::look {

// A control that has the keyboard shows it with its own border, this thick.
// The room for it is always there, so nothing moves when the border appears.
inline constexpr float kFocusBorder = 1.5f;

// "look/button/Save", or "look/button/Save 2" for the second one of a view.
// bamboui remembers the keyboard by this name.
[[nodiscard]] std::string control_key(std::string_view kind, std::string_view name);

// Makes `element` a control: `press` runs on a click, on Enter and on Space.
// Only Tab moves the keyboard here; a click leaves it in the text.
void make_control(bamboo::Ui& ui, bamboo::Element& element, const std::string& key, std::function<void()> press);

// The keyboard is on this control, and it came there by the keyboard.
[[nodiscard]] bool shows_keyboard(const bamboo::Ui& ui, std::string_view key);

// Paint under the pointer. Call it last: it copies all the rest.
void colour_when_hovered(bamboo::Element& element, Color colour);

} // namespace guoi::look
