// The open question. Others open one with ask() from widgets.hpp.
#pragma once

#include <bamboo/core/app.hpp>

namespace guoi::look {

// The name of the question for the keyboard: Tab stays inside it.
inline constexpr std::string_view kQuestionArea = "look/question";

[[nodiscard]] bool question_open();
// A key press while the question is open. True = used; the others go to the
// text field or the button that has the keyboard.
[[nodiscard]] bool key_in_question(const bamboo::Ui& ui, int key, int mods);
// The question on screen; only while question_open().
[[nodiscard]] bamboo::Element question_view(bamboo::Ui& ui);

} // namespace guoi::look
