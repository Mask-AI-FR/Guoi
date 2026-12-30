// The two brackets that belong together.
#pragma once

#include "editor/pane.hpp"

#include <optional>
#include <utility>

namespace guoi::editor {

using BracketPair = std::pair<text::Range, text::Range>; // in the order of the text

// When `at` is next to one of them.
[[nodiscard]] std::optional<BracketPair> brackets_at(const Pane& pane, text::Position at);

} // namespace guoi::editor
