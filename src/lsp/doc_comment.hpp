// Comments in C and C++ carry commands for Doxygen: "@param count how many".
// Servers pass them on as they are. Here they become what a person would have
// written instead.
#pragma once

#include "syntax/syntax.hpp"

#include <string>

namespace guoi::lsp {

// Markdown in and Markdown out, about code of `language`. Comments of other
// languages come back as they are: there "\b" may be a word of the text.
[[nodiscard]] std::string readable_comment(std::string markdown, const syntax::Language& language);

} // namespace guoi::lsp
