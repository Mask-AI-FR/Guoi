// Which parts of a file can be folded away.
#pragma once

#include "syntax/shape.hpp"
#include "syntax/syntax.hpp"
#include "syntax/tree.hpp"

#include <vector>

namespace guoi::syntax {

struct FoldSource {
    const TSTree* tree;
    const TSLanguage* language;
    const Shape& shape;
    const Pause& stop;
};
// By the tree: blocks, long lists, definitions, comments, groups of imports.
// False when it was stopped.
[[nodiscard]] bool add_folds(const FoldSource& from, std::vector<Fold>& folds);
// Without a tree: everything that is indented deeper than the line above it,
// and comments of several lines.
void add_folds(const Language& language, const text::Text& text, const Shape& shape, std::vector<Fold>& folds);

// In order, one per line, the bigger one first; never one half inside another.
void tidy(std::vector<Fold>& folds);

} // namespace guoi::syntax
