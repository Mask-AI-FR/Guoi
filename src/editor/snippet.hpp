// Reads a suggestion with places to fill in: "for ${1:name} in $2:\n\t$0".
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::editor {

// Bytes of the text. Places with the same number are filled in together; 0 is
// where the caret ends up.
struct SnippetPlace {
    int number = 0;
    std::size_t from = 0;
    std::size_t to = 0;
};

struct Snippet {
    std::string text;
    std::vector<SnippetPlace> places; // in the order of the text; empty when it has none
};

// Every line but the first starts with `indent`, and a tab becomes `step`. What
// makes no sense as a place stays as it is written.
[[nodiscard]] Snippet read_snippet(std::string_view written, std::string_view indent, std::string_view step);

} // namespace guoi::editor
