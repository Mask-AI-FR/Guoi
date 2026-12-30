// The functions and types of a file without a parser: what stands behind words
// such as "proc", "module" and "Scenario:", which its language names in
// languages/languages.json.
#pragma once

#include "syntax/shape.hpp"
#include "syntax/symbols.hpp"
#include "syntax/syntax.hpp"

#include <optional>
#include <string_view>
#include <vector>

namespace guoi::syntax {

struct Definition {
    int from = 0; // the name, in bytes of its line
    int to = 0;
    SymbolKind kind = SymbolKind::other;
};

// What a line gives a name to, if anything. `spans` are the simple colours of
// the line: they tell keywords from the same words in a comment.
[[nodiscard]] std::optional<Definition> definition_in(const Language& language, std::string_view line, const std::vector<Span>& spans);

// All of a file. Nothing comes back when `stop` ended it.
[[nodiscard]] std::optional<std::vector<Symbol>> definitions(const Language& language, const text::Text& text, const Shape& shape,
                                                             const Pause& stop);

// "begin" can stand as far left as the name above it, so the indentation alone
// does not fold such a function.
[[nodiscard]] std::vector<Fold> folds_of(const std::vector<Symbol>& definitions, const Shape& shape);

} // namespace guoi::syntax
