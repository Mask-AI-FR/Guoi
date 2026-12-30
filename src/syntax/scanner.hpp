// Colours without a parser: comments, texts, numbers, keywords and names, found by
// looking at the signs. For small languages, and when a parser is missing.
#pragma once

#include "syntax/language.hpp"
#include "syntax/painter.hpp"

namespace guoi::syntax {

[[nodiscard]] Rows scan(const Language& language, const text::Text& text, Lines lines);
// A piece of a line, on its own.
[[nodiscard]] std::vector<Span> scan(const Language& language, std::string_view piece);

} // namespace guoi::syntax
