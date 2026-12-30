#include "syntax/unread.hpp"

#include "syntax/tree.hpp"

#include <algorithm>
#include <cstdint>

namespace guoi::syntax {

namespace {

// Moves through a tree with an owner for its memory.
class Walk {
public:
    explicit Walk(TSNode start) : m_cursor(ts_tree_cursor_new(start)) {}
    ~Walk() { ts_tree_cursor_delete(&m_cursor); }
    Walk(const Walk&) = delete;
    Walk& operator=(const Walk&) = delete;

    [[nodiscard]] TSNode node() const { return ts_tree_cursor_current_node(&m_cursor); }
    [[nodiscard]] std::uint32_t depth() const { return m_depth; }
    // To the first child that ends behind this byte.
    bool down(std::size_t byte) {
        const bool found = ts_tree_cursor_goto_first_child_for_byte(&m_cursor, static_cast<std::uint32_t>(byte)) >= 0 || down_slowly(byte);
        if (found) ++m_depth;
        return found;
    }
    bool next() { return ts_tree_cursor_goto_next_sibling(&m_cursor); }
    // To the next node that is not inside of this one, however far up. Children
    // come in order: behind `to` there is nothing to see. `passed` moves to the
    // end of what lies behind. False at the end.
    bool go_on(std::size_t to, std::size_t& passed) {
        passed = std::max<std::size_t>(passed, ts_node_end_byte(node()));
        while (ts_node_start_byte(node()) >= to || !next()) {
            if (!up()) return false;
            passed = std::max<std::size_t>(passed, ts_node_end_byte(node()));
        }
        return true;
    }

private:
    // The quick way misses the children behind a piece without a name.
    bool down_slowly(std::size_t byte) {
        if (!ts_tree_cursor_goto_first_child(&m_cursor)) return false;
        do {
            if (ts_node_end_byte(node()) > byte) return true;
        } while (next());
        ts_tree_cursor_goto_parent(&m_cursor);
        return false;
    }
    bool up() {
        if (!ts_tree_cursor_goto_parent(&m_cursor)) return false;
        --m_depth;
        return true;
    }

    TSTreeCursor m_cursor;
    std::uint32_t m_depth = 0;
};

// Between the children of a broken part lies what the parser skipped. The
// children it kept are whole things, or single signs and words.
void look_at(TSNode broken, std::size_t from, std::size_t to, std::vector<Unread>& out) {
    std::size_t at = from;
    const std::size_t end = std::min<std::size_t>(to, ts_node_end_byte(broken));
    Walk walk(broken);
    for (bool more = walk.down(at); more && at < end; more = walk.next()) {
        const TSNode child = walk.node();
        const std::size_t start = ts_node_start_byte(child);
        const std::size_t stop = ts_node_end_byte(child);
        const bool is_broken = ts_node_is_error(child); // it brings what stands in front of it
        if (start > at && !is_broken) out.push_back({at, std::min(start, end)});
        const bool is_leaf = ts_node_child_count(child) == 0 && !is_broken;
        if (is_leaf && start < stop && start < end) out.push_back({start, stop, true});
        at = std::max(at, stop);
    }
    if (at < end) out.push_back({at, end});
}

// The search for colours goes to this node, but no deeper.
bool is_too_deep(TSNode node, std::uint32_t depth) { return depth == kDeepestSearch && ts_node_child_count(node) > 0; }

// A single sign nobody expected is an error without having one. And only what
// has this many nodes inside can be nested too deep.
bool needs_a_look(TSNode node, std::uint32_t depth) {
    return ts_node_has_error(node) || ts_node_is_error(node) || ts_node_descendant_count(node) > kDeepestSearch - depth;
}

} // namespace

std::vector<Unread> unread(TSNode root, std::size_t from, std::size_t to) {
    std::vector<Unread> out;
    Walk walk(root);
    // The end of what was passed. A broken part can begin behind its first
    // sign: that one belongs to nothing else, so it is unread too.
    std::size_t passed = from;
    bool more = true;
    while (more) {
        const TSNode node = walk.node();
        const bool here = ts_node_start_byte(node) < to && ts_node_end_byte(node) > from;
        bool down = false;
        if (here && is_too_deep(node, walk.depth())) {
            out.push_back({ts_node_start_byte(node), ts_node_end_byte(node)});
        } else if (here && needs_a_look(node, walk.depth())) {
            if (ts_node_is_error(node)) look_at(node, passed, to, out);
            down = walk.down(from);
        }
        more = down || walk.go_on(to, passed);
    }
    std::ranges::sort(out, {}, &Unread::from);
    return out;
}

} // namespace guoi::syntax
