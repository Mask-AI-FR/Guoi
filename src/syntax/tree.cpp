#include "syntax/tree.hpp"

#include <algorithm>
#include <ctime>

namespace guoi::syntax {

Parser new_parser(const TSLanguage* language) {
    Parser parser(ts_parser_new());
    ts_parser_set_language(parser.get(), language);
    return parser;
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

} // namespace guoi::syntax
