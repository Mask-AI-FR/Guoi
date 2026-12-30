// Finds the parts of a tree that are written in another language.
#pragma once

#include "syntax/embedded.hpp"

#include <vector>

namespace guoi::syntax {

// The parts that something between two bytes speaks about, in no order. A part
// may lie outside of them: the word behind ``` names the language of what follows.
[[nodiscard]] std::vector<Region> regions(const Layer& layer, std::uint32_t from, std::uint32_t to);

// The parts that only make sense together, such as the page around the code of
// a PHP file: a tag can open before the code and close behind it.
[[nodiscard]] std::vector<Region> whole_regions(const Layer& layer);

} // namespace guoi::syntax
