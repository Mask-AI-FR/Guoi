// "@if (open)", "@endforeach", "@csrf": how pages of Laravel, Angular and
// ASP.NET say what the program does with them.
#pragma once

#include "syntax/slots.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace guoi::syntax {

// The word and what stands in brackets behind it, when one begins at `at`.
// "@media", "me@if.example" and the attribute @error="..." are something else.
[[nodiscard]] std::optional<Slot> directive_at(std::string_view text, std::size_t at);

// "@code { ... }", "@functions { ... }" and "@{ ... }": a part of the page that
// is C# up to the bracket that closes it.
[[nodiscard]] std::optional<Slot> code_at(std::string_view text, std::size_t at);

} // namespace guoi::syntax
