// Puts a snippet into the text, and goes through its places.
#pragma once

#include "editor/pane.hpp"

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::editor {

using OtherEdits = std::vector<std::pair<text::Range, std::string>>;

void insert_snippet(Pane& pane, text::Range replaced, std::string_view written, const OtherEdits& also);
// To the next place, or back. False when no snippet is being filled in.
bool visit_place(Pane& pane, bool back);

} // namespace guoi::editor
