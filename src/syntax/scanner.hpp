// Colours without a parser: comments, texts, numbers, keywords and names, found by
// looking at the signs. For small languages, and when a parser is missing.
#pragma once

#include "syntax/language.hpp"
#include "syntax/painter.hpp"

namespace guoi::syntax {

[[nodiscard]] Rows scan(const Language& language, const text::Text& text, Lines lines);
// Each line on its own, whatever is open above it. For the gaps a parser
// leaves: they are painted a few lines at a time, and an edit further up says
// nothing about them.
[[nodiscard]] Rows scan_alone(const Language& language, const text::Text& text, Lines lines);
// The parts of a file that are in this language, such as code in a README.
[[nodiscard]] Rows scan(const Language& language, const text::Text& text, Lines lines, const std::vector<TSRange>& parts);
// A piece of a line, on its own.
[[nodiscard]] std::vector<Span> scan(const Language& language, std::string_view piece);

// "int", "String": types that nobody has to define. They look like all others.
[[nodiscard]] bool is_basic_type(std::string_view word);

// Nothing but a comment up to the end of the line.
[[nodiscard]] bool is_comment(const Language& language, std::string_view line);

} // namespace guoi::syntax
