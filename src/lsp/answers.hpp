// Reads what servers answer into our own types. A server can say anything:
// what makes no sense is left out, places stay inside the text, and lists
// without an end are cut.
#pragma once

#include "lsp/positions.hpp"
#include "lsp/servers.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace guoi::lsp {

using Edits = std::vector<std::pair<text::Range, std::string>>;

// The text of any file as the user sees it: an open one as it is in the window,
// others from disk. Reads files, so only for helper threads.
class Library {
public:
    explicit Library(std::map<std::string, text::Text> open) : m_texts(std::move(open)) {}
    [[nodiscard]] const text::Text& text(const std::string& path);

private:
    std::map<std::string, text::Text> m_texts;
};

[[nodiscard]] std::optional<Hover> read_hover(const json::Value& result, Places& places);
[[nodiscard]] std::optional<Signature> read_signature(const json::Value& result);
// The problems of the file `path`.
[[nodiscard]] std::vector<editor::Mark> read_marks(const json::Value& diagnostics, Places& places, const std::string& path);
// Sorted, and nothing at all when two of them speak about the same words:
// half a change would damage the code.
[[nodiscard]] Edits read_edits(const json::Value& edits, Places& places);
[[nodiscard]] std::vector<Place> read_places(const json::Value& result, Library& library, Units units);
// Nothing when the server wants something else than changing words, such as
// deleting a file. We tell servers that we do not do that.
[[nodiscard]] std::optional<std::vector<FileEdit>> read_file_edits(const json::Value& result, Library& library, Units units);

// Text without any markup, written so that Markdown shows it as it is.
[[nodiscard]] std::string plain_as_markdown(std::string_view words);
// What servers call MarkupContent, MarkedString or just a text.
[[nodiscard]] std::string read_markdown(const json::Value& content);
// Cuts between two characters, never inside one, and says so with "…".
[[nodiscard]] std::string shortened(std::string text, std::size_t longest);

} // namespace guoi::lsp
