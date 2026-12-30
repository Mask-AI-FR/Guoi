// Accents, dead keys, and languages whose letters are put together from
// several keys. The system hands us the unfinished word and then the result.
#pragma once

#include "editor/pane.hpp"
#include "editor/row_text.hpp"

#include <bamboo/ui/element.hpp>

#include <optional>

namespace guoi::editor {

void listen_to_input_method(Pane& pane, bamboo::Element& code);
// What is being put together at the caret, if anything, and where its own caret is.
struct Composing {
    Unfinished word;
    int caret = 0; // bytes into the word
};
[[nodiscard]] std::optional<Composing> composing(const Pane& pane);

} // namespace guoi::editor
