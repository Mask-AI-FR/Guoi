// tree-sitter's objects with an owner, and how it reads a Text.
#pragma once

#include "text/text.hpp"

#include <tree_sitter/api.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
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

// A search for patterns in a tree, with limits. It finds nothing that begins
// deeper than kDeepestSearch: tree-sitter keeps what it has begun on each level
// and goes through all of it at every node, so a chain of a million calls would
// take days.
inline constexpr std::uint32_t kDeepestSearch = 2'000;
[[nodiscard]] Cursor new_cursor();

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

// What lies around the nodes of one tree, which has to stay as long as this
// does. tree-sitter looks for a parent from the top of the file each time: where
// things are nested ten thousand levels deep, to ask every node for its own
// takes minutes. This remembers the way to the last node, and the next one is
// mostly close to it.
class Surroundings {
public:
    explicit Surroundings(TSNode root) : m_root(root) {}

    // From the whole file down to the parent. Good until the next call. Nothing
    // for the whole file, and nothing for an empty node: it has no letters to
    // colour, and for those tree-sitter calls itself once for each level, until
    // a deep file ends the program.
    [[nodiscard]] std::span<const TSNode> of(TSNode node);
    [[nodiscard]] TSNode parent(TSNode node);

private:
    void go_down(TSNode node);

    TSNode m_root;
    std::vector<TSNode> m_way;
};

} // namespace guoi::syntax
