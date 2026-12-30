// Text with places to fill in. Language servers write such texts with choices,
// variables and places inside places; the editor knows $1, ${1:words} and $0.
#pragma once

#include <string>
#include <string_view>

namespace guoi::complete {

// What the variables of a snippet stand for.
struct SnippetWorld {
    std::string file_name; // "orders.py"
    std::string selected;
};

// The same snippet in the form View::insert_snippet() takes. Never fails: what
// makes no sense stays as text.
[[nodiscard]] std::string simple_snippet(std::string_view snippet, const SnippetWorld& world = {});

// Plain text in that form, so that none of its signs means a place.
[[nodiscard]] std::string as_snippet(std::string_view plain);

// What a simple snippet puts into the file before anything is filled in.
[[nodiscard]] std::string without_places(std::string_view simple);

} // namespace guoi::complete
