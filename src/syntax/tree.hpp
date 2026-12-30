// tree-sitter's objects with an owner, and how it reads a Text.
#pragma once

#include "text/text.hpp"

#include <tree_sitter/api.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::syntax {

struct Deleter {
    void operator()(TSTree* tree) const { ts_tree_delete(tree); }
    void operator()(TSParser* parser) const { ts_parser_delete(parser); }
    void operator()(TSQuery* query) const { ts_query_delete(query); }
    void operator()(TSQueryCursor* cursor) const { ts_query_cursor_delete(cursor); }
};
using Tree = std::unique_ptr<TSTree, Deleter>;
using Parser = std::unique_ptr<TSParser, Deleter>;
using Cursor = std::unique_ptr<TSQueryCursor, Deleter>;

[[nodiscard]] Parser new_parser(const TSLanguage* language);

// Goes on with a parse until it is done or `pause` says to stop; then nothing
// comes back and the same call goes on where it stopped.
using Pause = std::function<bool()>;
[[nodiscard]] Tree parse(TSParser* parser, const text::Text& text, const TSTree* old, const Pause& pause);

// Some texts send a parser on detours without an end. This asks for a pause
// after so much work of the calling thread, however busy the computer is with
// other things.
[[nodiscard]] Pause after_work(std::chrono::milliseconds limit);
inline constexpr std::chrono::seconds kPatience{8};

// Moves everything behind a change to its new place, so that the next parse
// can use what did not change.
[[nodiscard]] TSInputEdit edit_of(const text::Change& change);

[[nodiscard]] inline TSPoint point(text::Position at) {
    return {static_cast<std::uint32_t>(at.line), static_cast<std::uint32_t>(at.column)};
}
[[nodiscard]] inline text::Position position(TSPoint at) {
    return {static_cast<int>(at.row), static_cast<int>(at.column)};
}

// The words behind the nodes of a tree. Copies only what lies across two
// blocks of the text.
class NodeText {
public:
    explicit NodeText(const text::Text& text) : m_text(text) {}
    // Good until the next call.
    [[nodiscard]] std::string_view between(std::size_t from, std::size_t to);
    [[nodiscard]] std::string_view of(TSNode node) { return between(ts_node_start_byte(node), ts_node_end_byte(node)); }

private:
    text::Text m_text;
    std::string_view m_block;
    std::size_t m_block_start = 0;
    std::string m_copy;
};

} // namespace guoi::syntax
