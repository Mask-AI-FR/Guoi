// The other places where the selected text stands too.
#pragma once

#include "editor/pane.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::editor {

struct Wanted {
    std::string words;
    bool whole = false; // a whole word is selected: "cat" is not looked for in "category"
};
// What is selected at the last cursor, when it makes sense to look for it.
[[nodiscard]] std::optional<Wanted> selected_words(const Pane& pane);

// Where each of them starts, in one piece of text: all, or those that reach into
// the bytes between `from` and `to`.
[[nodiscard]] std::vector<std::size_t> places_in(std::string_view text, const Wanted& wanted, std::size_t from = 0,
                                                 std::size_t to = std::string_view::npos);
// The first one that starts at or after `from`, and before `to`.
[[nodiscard]] std::optional<std::size_t> next_place(const text::Text& text, const Wanted& wanted, std::size_t from, std::size_t to);

} // namespace guoi::editor
