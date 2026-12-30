// Edits carried out on a copy of the text. Thousands of them in a text of
// megabytes take a while, so any thread may do it; the document only takes over
// what came out.
#pragma once

#include "editor/places.hpp"
#include "text/text.hpp"

#include <vector>

namespace guoi::editor {

struct Edited {
    text::Text before;
    text::Text after;
    std::vector<text::Change> changes; // in the order they happened, as listeners hear them
    Moves moves;                       // where the places of `before` are now
};

// The edits speak about the text as it is, do not overlap, and may come in any order.
[[nodiscard]] Edited edited(const text::Text& text, std::vector<text::Edit> edits);
// The way from one text to another: only what is between their common start and
// their common end.
[[nodiscard]] Edited difference(const text::Text& before, const text::Text& after);

} // namespace guoi::editor
