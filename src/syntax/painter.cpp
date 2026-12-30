#include "syntax/painter.hpp"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <tuple>

namespace guoi::syntax {

namespace {

// More open matches than this only happen in huge lists and tables. The oldest
// are then dropped, which can cost a colour but never the time of the reader.
constexpr std::uint32_t kMostOpenMatches = 256;

// A later pattern wins over an earlier one, unless a number says otherwise.
// Ours come after all of theirs, whatever their numbers are.
std::uint32_t rank_of(const Query& query, std::uint32_t pattern) {
    constexpr std::uint32_t kUsual = 100;
    constexpr std::uint32_t kOurs = 1'000'000'000;
    if (query.is_ours(pattern)) return kOurs + pattern;
    std::uint32_t priority = kUsual;
    if (const auto text = query.setting(pattern, "priority")) {
        std::from_chars(text->data(), text->data() + text->size(), priority);
    }
    return std::min(priority, 1000u) * 100'000u + pattern;
}

// A piece the parser kept whole is a keyword as a whole or not at all: the "in"
// a longer text begins with is none.
bool begins_in(const std::vector<Unread>& places, std::size_t start, std::size_t end) {
    const auto after = std::ranges::upper_bound(places, start, {}, &Unread::from);
    if (after == places.begin()) return false;
    const Unread& place = *std::prev(after);
    return place.is_one_piece ? start == place.from && end >= place.to : start < place.to;
}

bool is_word(TSNode node) {
    const char first = *ts_node_type(node);
    return !ts_node_is_named(node) && ((first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z'));
}

} // namespace

Painter::Painter(const text::Text& text, Lines lines) : m_text(text), m_words(text), m_lines(lines) {
    m_from = text.line_start(lines.first);
    m_kinds.assign(text.line_end(lines.last - 1) - m_from, Kind::plain);
}

void Painter::add(const Grammar& grammar, TSNode root, const std::vector<TSRange>* only) {
    if (!grammar.colours || m_kinds.empty()) return;
    const Cursor cursor(ts_query_cursor_new());
    ts_query_cursor_set_match_limit(cursor.get(), kMostOpenMatches);
    ts_query_cursor_set_byte_range(cursor.get(), static_cast<std::uint32_t>(from()), static_cast<std::uint32_t>(to()));
    ts_query_cursor_exec(cursor.get(), grammar.colours.get(), root);
    std::vector<Piece> pieces;
    TSQueryMatch match;
    while (ts_query_cursor_next_match(cursor.get(), &match)) {
        if (grammar.colours.holds(match, m_words)) collect(grammar, match, pieces);
    }
    paint(pieces, only);
}

void Painter::add(const Rows& guess) {
    int line = guess.first;
    for (const std::vector<Span>& row : guess.spans) {
        const std::size_t top = m_text.line_start(line++);
        for (const Span& span : row) fill(top + static_cast<std::size_t>(span.from), top + static_cast<std::size_t>(span.to), span.kind);
    }
}

void Painter::add(const Rows& guess, const std::vector<Unread>& places) {
    int line = guess.first;
    for (const std::vector<Span>& row : guess.spans) {
        const std::size_t top = m_text.line_start(line++);
        for (const Span& span : row) {
            // Parsers find comments everywhere, so what looks like one here is
            // something else: the "//" of an address.
            if (span.kind == Kind::comment) continue;
            const std::size_t start = top + static_cast<std::size_t>(span.from);
            const std::size_t end = top + static_cast<std::size_t>(span.to);
            if (begins_in(places, start, end) && !has_colour(start)) fill(start, end, span.kind);
        }
    }
}

void Painter::clear(const std::vector<TSRange>& ranges) {
    for (const TSRange& range : ranges) fill(range.start_byte, range.end_byte, Kind::plain);
}

void Painter::collect(const Grammar& grammar, const TSQueryMatch& match, std::vector<Piece>& pieces) const {
    for (std::uint16_t i = 0; i < match.capture_count; ++i) {
        const auto& paint = grammar.paints[match.captures[i].index];
        if (!paint) continue;
        const TSNode node = match.captures[i].node;
        const std::uint32_t start = ts_node_start_byte(node);
        const std::uint32_t end = ts_node_end_byte(node);
        if (end <= from() || start >= to()) continue;
        const Kind kind = paint->words_are_keywords && is_word(node) ? Kind::keyword : paint->kind;
        const std::uint32_t pattern = match.pattern_index;
        pieces.push_back({start, end, ts_node_descendant_count(node), rank_of(grammar.colours, pattern), kind,
                          grammar.colours.is_ours(pattern), paint->gives_way, paint->covers});
    }
}

// One piece of code with several names. The last says it best, but "a name"
// never takes the colour away that "a function" gave: parsers do not agree on
// which comes first. Our own corrections always win.
const Painter::Piece& Painter::best_of(std::span<const Piece> pieces) {
    const Piece* best = &pieces.front();
    for (const Piece& next : pieces.subspan(1)) {
        if (next.is_ours || !looks_plain(next.kind) || looks_plain(best->kind)) best = &next;
    }
    return *best;
}

// From the outside to the inside, so the smallest piece is painted last.
void Painter::paint(std::vector<Piece>& pieces, const std::vector<TSRange>* only) {
    std::ranges::sort(pieces, {}, [](const Piece& piece) {
        return std::tuple(piece.from, ~piece.to, ~piece.inside, piece.rank);
    });
    const auto same = [](const Piece& a, const Piece& b) { return a.from == b.from && a.to == b.to && a.inside == b.inside; };
    for (std::size_t i = 0; i < pieces.size();) {
        std::size_t next = i + 1;
        while (next < pieces.size() && same(pieces[i], pieces[next])) ++next;
        const Piece& best = best_of(std::span(pieces).subspan(i, next - i));
        i = next;
        if (!best.gives_way || !has_colour(best.from)) fill(best, only);
    }
    for (const Piece& piece : pieces) {
        if (piece.covers) fill(piece, only);
    }
}

void Painter::fill(const Piece& piece, const std::vector<TSRange>* only) {
    if (!only) return fill(piece.from, piece.to, piece.kind);
    auto range = std::ranges::upper_bound(*only, piece.from, {}, &TSRange::end_byte);
    for (; range != only->end() && range->start_byte < piece.to; ++range) {
        fill(std::max(piece.from, range->start_byte), std::min(piece.to, range->end_byte), piece.kind);
    }
}

Kind Painter::kind(std::size_t at) const { return at >= from() && at < to() ? m_kinds[at - from()] : Kind::plain; }

void Painter::fill(std::size_t start, std::size_t end, Kind kind) {
    start = std::max(start, from());
    end = std::min(end, to());
    if (start >= end) return;
    std::fill(m_kinds.begin() + static_cast<std::ptrdiff_t>(start - m_from), m_kinds.begin() + static_cast<std::ptrdiff_t>(end - m_from), kind);
}

std::vector<Span> Painter::row(std::size_t from, std::size_t to) const {
    std::vector<Span> out;
    for (std::size_t at = from; at < to;) {
        const Kind kind = m_kinds[at - m_from];
        std::size_t end = at + 1;
        while (end < to && m_kinds[end - m_from] == kind) ++end;
        if (kind != Kind::plain) out.push_back({static_cast<int>(at - from), static_cast<int>(end - from), kind});
        at = end;
    }
    return out;
}

Rows Painter::rows() const {
    Rows out;
    out.first = m_lines.first;
    for (int line = m_lines.first; line < m_lines.last; ++line) {
        out.spans.push_back(row(m_text.line_start(line), m_text.line_end(line)));
    }
    return out;
}

} // namespace guoi::syntax
