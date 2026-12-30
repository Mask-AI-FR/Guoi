// The same place in a line, counted the three ways the app needs: bytes (how
// text is kept), UTF-16 units (what language servers speak) and cells (what the
// eye sees: a tab fills up to the next stop, a wide character takes two).
#pragma once

#include <cstddef>
#include <string>
#include <string_view>

namespace guoi::text {

struct Decoded {
    char32_t codepoint = 0;
    int bytes = 0; // 0 at the end of the string
};

// What is not UTF-8 is read as U+FFFD, byte by byte.
[[nodiscard]] Decoded decode(std::string_view bytes, std::size_t at);
[[nodiscard]] std::string encode(char32_t codepoint);

// Steps over what a person sees as one character, with its accents.
[[nodiscard]] int next_character(std::string_view line, int column);
[[nodiscard]] int previous_character(std::string_view line, int column);

// One character with its accents, as the screen shows it.
struct Shown {
    int next = 0;  // the byte after it
    int cells = 0; // 0 at the end of the line
};
// `cell` is where it starts, which decides how wide a tab is.
[[nodiscard]] Shown shown_at(std::string_view line, int column, int cell, int tab_size);
// A sign nobody can see, such as an escape code or one that turns the rest of the
// line around: it takes one cell all the same, and has a picture there.
[[nodiscard]] bool is_control(char32_t codepoint);
[[nodiscard]] std::string picture_of(char32_t control);
// The same words with these pictures. For everything a stranger may have written
// or named: what is on the screen has to be all there is. Line breaks and tabs stay.
[[nodiscard]] std::string all_seen(std::string_view words);

[[nodiscard]] int utf16_of_byte(std::string_view line, int column);
[[nodiscard]] int byte_of_utf16(std::string_view line, int units);

[[nodiscard]] int cell_of_byte(std::string_view line, int column, int tab_size);
// The character whose cell holds `cell`; its nearer edge when `nearest` is set,
// which is what a click between two letters means.
[[nodiscard]] int byte_of_cell(std::string_view line, float cell, int tab_size, bool nearest);

} // namespace guoi::text
