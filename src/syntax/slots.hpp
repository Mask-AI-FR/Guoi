// Places in a page or in settings that a program fills in later: "{{ name }}",
// "{% if open %}", "<%= price %>". They are written in another language than
// the file around them, and that file only makes sense without them.
#pragma once

#include "syntax/language.hpp"
#include "syntax/painter.hpp"

#include <tree_sitter/api.h>

#include <cstddef>
#include <string_view>
#include <vector>

namespace guoi::syntax {

struct Slot {
    std::size_t from = 0;
    std::size_t inside = 0;    // behind the opening signs
    std::size_t close = 0;     // the closing signs
    std::size_t to = 0;
    bool is_comment = false;   // "{# for the reader #}"
    bool begins_with_tag = false; // "{% block", "{{#each": the first word says what happens, whatever it is
};

// All slots of a text, in order.
[[nodiscard]] std::vector<Slot> slots(std::string_view text);

// The text between the slots, for its parser. Empty when there is no slot.
[[nodiscard]] std::vector<TSRange> between(const std::vector<Slot>& slots, const text::Text& text);

// The language of our list with the words of slots. In a file of its own,
// nobody knows what stands between them.
inline constexpr std::string_view kSlotWords = "template";

// The signs quiet, and the words inside in their colours. A slot in a comment
// is a comment. `file` is the language around the slots.
void paint_slots(Painter& painter, const std::vector<Slot>& slots, const text::Text& text, const Language& file);

} // namespace guoi::syntax
