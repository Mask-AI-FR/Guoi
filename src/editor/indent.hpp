// How far lines start from the left: what a new line begins with, and what one
// press of Tab is.
#pragma once

#include "editor/pane.hpp"

#include <string>
#include <string_view>

namespace guoi::editor {

// One step: spaces, or a tab when the file uses those.
[[nodiscard]] std::string indent_step(const Options& options);
// The spaces and tabs a line starts with.
[[nodiscard]] std::string_view indent_of(std::string_view line);

// Whether a place is inside a string or a comment, as far as the colours tell.
[[nodiscard]] bool in_words(const Pane& pane, text::Position place);

// What the text before the caret says about the next line.
struct Opened {
    bool deeper = false;  // it starts one step further to the right
    bool closes = false;  // what follows the caret belongs on a line of its own
};
[[nodiscard]] Opened opened_by(const Pane& pane, text::Position place, std::string_view before, std::string_view after);

// The start of the line whose bracket `closing` would close at this place, or
// nothing when there is none near.
[[nodiscard]] std::string indent_of_opening(const Pane& pane, std::size_t place, char closing, bool& found);

} // namespace guoi::editor
