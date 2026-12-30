// The order of an explanation: the line of code first, then the words.
#pragma once

#include "lsp/passages.hpp"

#include <vector>

namespace guoi::lsp {

// clangd tells in words what a thing is called and what it takes and gives, and
// writes the line of code that says all of it at the very end. That line comes
// first here, and what it says is not said twice. Anything else stays as it is.
[[nodiscard]] std::vector<Passage> code_first(std::vector<Passage> passages);

} // namespace guoi::lsp
