#include "syntax/tree.hpp"

#include <algorithm>
#include <ctime>

namespace guoi::syntax {

Parser new_parser(const TSLanguage* language) {
    Parser parser(ts_parser_new());
    ts_parser_set_language(parser.get(), language);
    return parser;
}

Cursor new_cursor() {
    // More open matches than this only happen in huge lists and tables. The
    // oldest are then dropped, which can cost a colour but never the time of the
    // reader.
    constexpr std::uint32_t kMostOpenMatches = 256;
    Cursor cursor(ts_query_cursor_new());
    ts_query_cursor_set_match_limit(cursor.get(), kMostOpenMatches);
    ts_query_cursor_set_max_start_depth(cursor.get(), kDeepestSearch);
    return cursor;
}

namespace {

const char* read_block(void* payload, std::uint32_t at, TSPoint, std::uint32_t* size) {
    const std::string_view block = static_cast<const text::Text*>(payload)->block_at(at);
    *size = static_cast<std::uint32_t>(block.size());
    return block.data();
}

std::chrono::nanoseconds work_of_this_thread() {
    timespec now{};
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &now);
    return std::chrono::seconds(now.tv_sec) + std::chrono::nanoseconds(now.tv_nsec);
}

bool pause_asked(TSParseState* state) { return (*static_cast<const Pause*>(state->payload))(); }

} // namespace

Tree parse(TSParser* parser, const text::Text& text, const TSTree* old, const Pause& pause) {
    // Neither is changed: the C interface only has no way to say so.
    const TSInput input{const_cast<text::Text*>(&text), read_block, TSInputEncodingUTF8, nullptr};
    TSParseOptions options{};
    if (pause) options = {const_cast<Pause*>(&pause), pause_asked};
    return Tree(ts_parser_parse_with_options(parser, old, input, options));
}

Pause after_work(std::chrono::milliseconds limit) {
    return [end = work_of_this_thread() + limit] { return work_of_this_thread() >= end; };
}

TSInputEdit edit_of(const text::Change& change) {
    const auto start = static_cast<std::uint32_t>(change.at);
    return {start,
            start + static_cast<std::uint32_t>(change.removed),
            start + static_cast<std::uint32_t>(change.added),
            point(change.start),
            point(change.old_end),
            point(change.new_end)};
}

std::string_view NodeText::between(std::size_t from, std::size_t to) {
    to = std::min(to, m_text.size());
    if (from >= to) return {};
    const bool in_block = from >= m_block_start && from < m_block_start + m_block.size();
    if (!in_block) {
        m_block = m_text.block_at(from);
        m_block_start = from;
    }
    if (to <= m_block_start + m_block.size()) return m_block.substr(from - m_block_start, to - from);
    m_copy = m_text.slice(from, to);
    return m_copy;
}

std::span<const TSNode> Surroundings::of(TSNode node) {
    const std::uint32_t from = ts_node_start_byte(node);
    const std::uint32_t to = ts_node_end_byte(node);
    if (from == to) return {};
    // Of two nodes with the same range, the range does not tell which one is
    // inside the other. So only what is wider counts.
    const auto is_around = [&](TSNode outer) {
        const std::uint32_t start = ts_node_start_byte(outer);
        const std::uint32_t end = ts_node_end_byte(outer);
        return start <= from && end >= to && end - start > to - from;
    };
    while (!m_way.empty() && !is_around(m_way.back())) m_way.pop_back();
    go_down(node);
    return m_way;
}

TSNode Surroundings::parent(TSNode node) {
    const std::span<const TSNode> outer = of(node);
    return outer.empty() ? TSNode{} : outer.back();
}

void Surroundings::go_down(TSNode node) {
    TSNode next = m_way.empty() ? m_root : ts_node_child_with_descendant(m_way.back(), node);
    for (; !ts_node_is_null(next) && !ts_node_eq(next, node); next = ts_node_child_with_descendant(next, node)) m_way.push_back(next);
}

} // namespace guoi::syntax
