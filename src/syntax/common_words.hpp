// Words that mean the same in nearly every language: "true" is a value, "int" a
// type. For the colours that need no parser.
#pragma once

#include "syntax/syntax.hpp"

#include <string_view>

namespace guoi::syntax {

// How a keyword of a language is painted. `is_setting`: in a file of settings,
// where "on" and "no" are values too.
[[nodiscard]] Kind kind_of_keyword(std::string_view keyword, bool is_setting);

// "int", "String": types that nobody has to define. They look like all others.
[[nodiscard]] bool is_basic_type(std::string_view word);

} // namespace guoi::syntax
