// The functions, types and headings of a file, by the questions in
// languages/queries: @symbol.function around the whole and @name for its name.
// Where a grammar puts the body next to the function instead of inside it,
// @symbol.end marks the body.
#pragma once

#include "syntax/grammar.hpp"
#include "syntax/shape.hpp"
#include "syntax/syntax.hpp"
#include "syntax/tree.hpp"

#include <vector>

namespace guoi::syntax {

struct FoundSymbol {
    Symbol symbol;
    std::uint32_t from = 0; // bytes, because several can stand in one line
    std::uint32_t to = 0;
};

struct SymbolSource {
    const Grammar& grammar;
    const TSTree* tree;
    const text::Text& text;
    const Pause& stop;
};
// False when it was stopped.
[[nodiscard]] bool add_symbols(const SymbolSource& from, std::vector<FoundSymbol>& found);

// The parts of the file whose symbols belong to the file, although they are in
// another language: the script of a page. Marked with @symbol.inside.
[[nodiscard]] std::vector<TSNode> parts_with_symbols(const SymbolSource& from);

// In order, each once, with the depth, and functions inside a type as methods.
[[nodiscard]] std::vector<Symbol> tidy(std::vector<FoundSymbol> found);

// In some grammars "[part]" is a line like all others, not the parent of the
// lines below it. Such a heading reaches to the next one, and its lines fold.
[[nodiscard]] std::vector<Fold> stretch_headings(std::vector<Symbol>& symbols, const Shape& shape);

} // namespace guoi::syntax
