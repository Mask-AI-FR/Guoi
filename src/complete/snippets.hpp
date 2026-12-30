// The small pieces of code from languages/snippets.json.
#pragma once

#include "syntax/language.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace guoi::complete {

struct Snippet {
    std::string word;  // what one types
    std::string title; // "Loop over a list"
    std::string body;  // in the simple form of snippet_text.hpp, except for variables
    bool anywhere = false; // also in the middle of a line
};

// By language id. Entries that make no sense are left out; a missing or broken
// file gives nothing, because the list works without snippets.
[[nodiscard]] std::map<std::string, std::vector<Snippet>> read_snippets(const std::filesystem::path& file);

// Reads the file once, on a helper thread. Until it is there, no snippets.
void load_snippets();
[[nodiscard]] const std::vector<Snippet>& snippets_for(const syntax::Language& language);

} // namespace guoi::complete
