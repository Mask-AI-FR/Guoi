// From all that a server says about a name, the part that fits into a list.
#pragma once

#include <string>
#include <string_view>

namespace guoi::lsp {

// "def cost() -> int" gives "int", "(property) name: string" gives "string".
// Empty when nothing is left to say about `label`, as in "class Item".
[[nodiscard]] std::string type_in(std::string_view signature, std::string_view label);

// The first signature of several, on one line, without a leading "(method)".
[[nodiscard]] std::string in_one_line(std::string_view signature);

// The code at the very beginning of a Markdown text: there some servers tell
// the type of what the text is about. Empty when it begins with words.
[[nodiscard]] std::string first_code(std::string_view markdown);

} // namespace guoi::lsp
