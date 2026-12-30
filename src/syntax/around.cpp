#include "syntax/around.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

namespace guoi::syntax {

namespace {

constexpr std::string_view kOpen = "([{<";
constexpr std::string_view kClose = ")]}>";
// Farther away than this, the other bracket is not on the screen anyway.
constexpr int kMostSiblings = 2000;
constexpr int kMostLines = 3000;

struct Bytes {
    std::size_t from = 0;
    std::size_t to = 0;
    [[nodiscard]] std::size_t size() const { return to - from; }
};

char byte_at(const text::Text& text, std::size_t at) {
    const std::string_view block = text.block_at(at);
    return block.empty() ? '\0' : block.front();
}

char partner(char sign) {
    if (const auto at = kOpen.find(sign); at != std::string_view::npos) return kClose[at];
    if (const auto at = kClose.find(sign); at != std::string_view::npos) return kOpen[at];
    return '\0';
}

bool is_sign(TSNode node, char sign) {
    const char* type = ts_node_type(node);
    return !ts_node_is_named(node) && type[0] == sign && type[1] == '\0';
}

std::optional<TSNode> partner_among(TSNode parent, TSNode bracket, char sign, char other) {
    const std::uint32_t count = ts_node_child_count(parent);
    const bool opens = kOpen.find(sign) != std::string_view::npos;
    // Nearly always one is the first child and the other the last.
    const TSNode edge = ts_node_child(parent, opens ? count - 1 : 0);
    const TSNode own_edge = ts_node_child(parent, opens ? 0 : count - 1);
    if (ts_node_eq(own_edge, bracket) && is_sign(edge, other)) return edge;
    // Between other things "<" and ">" compare numbers.
    if (sign == '<' || sign == '>') return std::nullopt;
    int depth = 0;
    TSNode next = bracket;
    for (int i = 0; i < kMostSiblings && !ts_node_is_null(next); ++i) {
        if (is_sign(next, sign)) ++depth;
        if (is_sign(next, other) && --depth == 0) return next;
        next = opens ? ts_node_next_sibling(next) : ts_node_prev_sibling(next);
    }
    return std::nullopt;
}

std::optional<std::size_t> partner_by_tree(const TSTree* tree, std::size_t at, char sign) {
    const auto start = static_cast<std::uint32_t>(at);
    const TSNode node = ts_node_descendant_for_byte_range(ts_tree_root_node(tree), start, start + 1);
    if (ts_node_is_null(node) || !is_sign(node, sign) || ts_node_is_missing(node)) return std::nullopt;
    const TSNode parent = ts_node_parent(node);
    if (ts_node_is_null(parent)) return std::nullopt;
    const auto found = partner_among(parent, node, sign, partner(sign));
    if (!found || ts_node_is_missing(*found)) return std::nullopt;
    return ts_node_start_byte(*found);
}

// Counts brackets of one sort from line to line. Those in texts and comments
// only count when the first one stands in a text or a comment too.
class Counter {
public:
    Counter(const text::Text& text, const LineColours& colours, char sign) : m_text(text), m_colours(colours), m_sign(sign) {}

    std::optional<text::Position> find(text::Position start) {
        const bool forward = kOpen.find(m_sign) != std::string_view::npos;
        m_in_words = in_words(start);
        const int step = forward ? 1 : -1;
        int line = start.line;
        for (int i = 0; i < kMostLines && line >= 0 && line < m_text.line_count(); ++i, line += step) {
            const std::string content = m_text.line(line);
            const int size = static_cast<int>(content.size());
            int column = line == start.line ? start.column : (forward ? 0 : size - 1);
            for (; column >= 0 && column < size; column += step) {
                const char sign = content[static_cast<std::size_t>(column)];
                if ((sign != m_sign && sign != partner(m_sign)) || in_words({line, column}) != m_in_words) continue;
                m_depth += sign == m_sign ? 1 : -1;
                if (m_depth == 0) return text::Position{line, column};
            }
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] bool in_words(text::Position at) const {
        const std::vector<Span>* spans = m_colours.find(at.line);
        if (!spans) return false;
        return std::ranges::any_of(*spans, [&](const Span& span) {
            return (span.kind == Kind::string || span.kind == Kind::comment) && at.column >= span.from && at.column < span.to;
        });
    }

    const text::Text& m_text;
    const LineColours& m_colours;
    char m_sign;
    bool m_in_words = false;
    int m_depth = 0;
};

bool word_sign(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || static_cast<unsigned char>(c) >= 0x80;
}

// The word a caret touches, on either side.
Bytes word_at(const text::Text& text, text::Position at) {
    const std::string line = text.line(at.line);
    auto from = static_cast<std::size_t>(at.column);
    auto to = from;
    while (from > 0 && word_sign(line[from - 1])) --from;
    while (to < line.size() && word_sign(line[to])) ++to;
    const std::size_t start = text.line_start(at.line);
    return {start + from, start + to};
}

// The lines a range touches, without the spaces around their content.
Bytes lines_of(const text::Text& text, text::Range range) {
    std::size_t from = text.line_start(range.start.line);
    std::size_t to = text.line_end(range.end.line);
    while (from < to && (byte_at(text, from) == ' ' || byte_at(text, from) == '\t')) ++from;
    while (to > from && (byte_at(text, to - 1) == ' ' || byte_at(text, to - 1) == '\t')) --to;
    return {from, to};
}

// The lines around it up to the next empty ones.
Bytes paragraph(const text::Text& text, text::Range range) {
    int first = range.start.line;
    int last = range.end.line;
    const auto filled = [&](int line) { return line >= 0 && line < text.line_count() && text.line_end(line) > text.line_start(line); };
    for (int i = 0; i < kMostLines && filled(first - 1); ++i) --first;
    for (int i = 0; i < kMostLines && filled(last + 1); ++i) ++last;
    return {text.line_start(first), text.line_end(last)};
}

void add_nodes(const TSTree* tree, Bytes range, std::vector<Bytes>& out) {
    TSNode node = ts_node_descendant_for_byte_range(ts_tree_root_node(tree), static_cast<std::uint32_t>(range.from),
                                                    static_cast<std::uint32_t>(range.to));
    for (; !ts_node_is_null(node); node = ts_node_parent(node)) {
        out.push_back({ts_node_start_byte(node), ts_node_end_byte(node)});
        // First what is in the brackets, then the brackets too.
        const std::uint32_t count = ts_node_child_count(node);
        if (count < 2) continue;
        const TSNode open = ts_node_child(node, 0);
        const TSNode close = ts_node_child(node, count - 1);
        const char sign = *ts_node_type(open);
        if (partner(sign) != '\0' && is_sign(open, sign) && is_sign(close, partner(sign))) {
            out.push_back({ts_node_end_byte(open), ts_node_start_byte(close)});
        }
    }
}

} // namespace

std::optional<Pair> brackets_at(const text::Text& text, const TSTree* tree, const LineColours& colours, text::Position at) {
    const std::size_t here = text.offset(at);
    const auto one = [&](std::size_t start) { return text::Range{text.position(start), text.position(start + 1)}; };
    for (const std::size_t place : {here, here - 1}) {
        if (place >= text.size()) continue; // also what is before the first byte
        const char sign = byte_at(text, place);
        if (partner(sign) == '\0') continue;
        std::optional<std::size_t> other = tree ? partner_by_tree(tree, place, sign) : std::nullopt;
        // "<" is a bracket only where the parser says so.
        if (!other && sign != '<' && sign != '>') {
            if (const auto found = Counter(text, colours, sign).find(text.position(place))) other = text.offset(*found);
        }
        if (other) return Pair{one(std::min(place, *other)), one(std::max(place, *other))};
    }
    return std::nullopt;
}

text::Range grow_range(const text::Text& text, const TSTree* tree, text::Range range) {
    const Bytes now{text.offset(range.start), text.offset(range.end)};
    std::vector<Bytes> wider{lines_of(text, range), paragraph(text, range), {0, text.size()}};
    if (range.start.line == range.end.line) wider.push_back(word_at(text, range.start));
    if (tree) add_nodes(tree, now, wider);
    const Bytes* best = nullptr;
    for (const Bytes& next : wider) {
        const bool holds_it = next.from <= now.from && next.to >= now.to && next.size() > now.size();
        if (holds_it && (!best || next.size() < best->size())) best = &next;
    }
    if (!best) return range;
    return {text.position(best->from), text.position(best->to)};
}

} // namespace guoi::syntax
