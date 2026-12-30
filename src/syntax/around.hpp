// What stands around the caret: the two brackets that belong together, and
// the next bigger piece of code. Runs on the window thread, so everything here
// looks at a limited part of the file.
#pragma once

#include "syntax/line_colours.hpp"
#include "syntax/syntax.hpp"
#include "syntax/tree.hpp"

#include <optional>
#include <utility>

namespace guoi::syntax {

using Pair = std::pair<text::Range, text::Range>;

// `tree` can be null; then the signs are counted, and the colours tell which
// ones stand in a text or a comment.
[[nodiscard]] std::optional<Pair> brackets_at(const text::Text& text, const TSTree* tree, const LineColours& colours, text::Position at);

[[nodiscard]] text::Range grow_range(const text::Text& text, const TSTree* tree, text::Range range);

} // namespace guoi::syntax
