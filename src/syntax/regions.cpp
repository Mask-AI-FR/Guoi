#include "syntax/regions.hpp"

#include "syntax/language.hpp"

#include <algorithm>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>

namespace guoi::syntax {

namespace {

// How a part is read: by a parser, or by its signs alone.
struct Way {
    std::string parser;
    const Language* simple = nullptr;
};

Way way_of(const Language& language) { return {language.parser, language.parser.empty() ? &language : nullptr}; }

// "py", "Python", "c++" and "language-js" all name a language somewhere.
Way way_named(std::string_view name) {
    if (name.starts_with("source,")) name.remove_prefix(name.find(',') + 1); // "[source,python]" of AsciiDoc
    name.remove_prefix(std::min(name.find_first_not_of(" ,"), name.size()));
    std::string wanted = lower_case(name.substr(0, name.find_first_of(" \t\r\n,{:")));
    if (wanted.starts_with("language-")) wanted.erase(0, 9);
    if (wanted.empty()) return {};
    // Our list first: CSS is read by the parser of SCSS.
    const auto listed = std::ranges::find(languages(), wanted, &Language::id);
    if (listed != languages().end()) return way_of(*listed);
    if (wanted.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string::npos && grammar(wanted)) return {wanted};
    for (const Language& language : languages()) {
        const bool fits = lower_case(language.name) == wanted ||
                          std::ranges::any_of(language.endings, [&](const std::string& ending) { return ending == "." + wanted; }) ||
                          std::ranges::any_of(language.programs, [&](const std::string& program) { return program == wanted; });
        if (fits) return way_of(language);
    }
    return {};
}

// A comment stays a comment, whatever is written in it. The "doc" of a
// "heredoc" says nothing about that: there, "<<SQL" names a language.
bool is_comment(TSNode node) {
    const std::string_view type = ts_node_type(node);
    const auto has = [&](std::string_view part) { return type.find(part) != std::string_view::npos; };
    return has("comment") || (has("doc") && !has("heredoc") && !has("nowdoc"));
}

TSRange range_of(TSNode node) {
    return {ts_node_start_point(node), ts_node_end_point(node), ts_node_start_byte(node), ts_node_end_byte(node)};
}

// What lies in both. Each list is in order. The script of a page ends and goes
// on around the code in the middle of it.
std::vector<TSRange> common(const std::vector<TSRange>& ranges, const std::vector<TSRange>& others) {
    std::vector<TSRange> out;
    for (const TSRange& range : ranges) {
        auto other = std::ranges::upper_bound(others, range.start_byte, {}, &TSRange::end_byte);
        for (; other != others.end() && other->start_byte < range.end_byte; ++other) {
            const TSRange& late = other->start_byte > range.start_byte ? *other : range;
            const TSRange& early = other->end_byte < range.end_byte ? *other : range;
            out.push_back({late.start_point, early.end_point, late.start_byte, early.end_byte});
        }
    }
    return out;
}

// What a pattern says about one part.
struct Found {
    std::optional<TSNode> content;
    std::string language;
    bool with_children = false;
};

class Finder {
public:
    Finder(const Query& query, const Layer& layer) : m_query(query), m_layer(layer), m_words(layer.text), m_around(ts_tree_root_node(layer.tree)) {}

    std::vector<Region> find(std::uint32_t from, std::uint32_t to) {
        const Cursor cursor = new_cursor();
        ts_query_cursor_set_byte_range(cursor.get(), from, to);
        ts_query_cursor_exec(cursor.get(), m_query.get(), ts_tree_root_node(m_layer.tree));
        TSQueryMatch match;
        while (ts_query_cursor_next_match(cursor.get(), &match)) {
            if (m_query.holds(match, m_words, m_around)) add(match);
        }
        // The same part can be found by several patterns. The last pattern of the
        // file knows best, if it names a language we have.
        std::ranges::stable_sort(m_found, {}, &Part::pattern);
        std::vector<Region> out;
        std::unordered_map<std::uint32_t, std::size_t> places; // by where a part begins
        for (Part& part : m_found) {
            const auto [place, is_new] = places.try_emplace(part.region.start(), out.size());
            if (is_new) out.push_back(std::move(part.region));
            else if (part.region.grammar || part.region.simple) out[place->second] = std::move(part.region);
        }
        return out;
    }

private:
    void add(const TSQueryMatch& match) {
        Found found;
        if (const auto name = m_query.setting(match.pattern_index, "injection.language")) found.language = *name;
        found.with_children = m_query.setting(match.pattern_index, "injection.include-children").has_value();
        for (std::uint16_t i = 0; i < match.capture_count; ++i) {
            const std::string& name = m_query.names()[match.captures[i].index];
            const TSNode node = match.captures[i].node;
            if (name == "injection.language") found.language = m_words.of(node);
            if (name == "injection.filename") found.language = language_for(std::string(m_words.of(node))).id;
            if (name != "injection.content") continue;
            if (found.content) finish(found, match.pattern_index);
            found.content = node;
        }
        if (found.content) finish(found, match.pattern_index);
    }

    void finish(const Found& found, std::uint32_t pattern) {
        if (is_comment(*found.content)) return;
        const bool is_piece = m_query.setting(pattern, "injection.combined").has_value();
        const TSNode parent = is_piece ? m_around.parent(*found.content) : TSNode{};
        // An empty piece has no parent here. The others are found on their own.
        if (is_piece && (ts_node_is_null(parent) || !m_joined.emplace(pattern, parent.id).second)) return;
        std::vector<TSRange> ranges = is_piece ? joined(parent, *found.content, found.with_children) : pieces(*found.content, found.with_children);
        if (const auto offset = m_query.offset(pattern)) shift(ranges, *offset);
        if (m_layer.ranges) ranges = common(ranges, *m_layer.ranges);
        std::erase_if(ranges, [](const TSRange& range) { return range.start_byte >= range.end_byte; });
        if (ranges.empty()) return;
        const Way way = way_named(found.language);
        m_found.push_back({{way.parser.empty() ? nullptr : grammar(way.parser), way.simple, std::move(ranges)}, pattern});
    }

    // The node without its named children: those belong to the outer language,
    // like the "> " in front of each line of a quote.
    static std::vector<TSRange> pieces(TSNode node, bool with_children) {
        std::vector<TSRange> out{range_of(node)};
        if (with_children || ts_node_named_child_count(node) == 0) return out;
        TSTreeCursor cursor = ts_tree_cursor_new(node);
        for (bool more = ts_tree_cursor_goto_first_child(&cursor); more; more = ts_tree_cursor_goto_next_sibling(&cursor)) {
            const TSNode child = ts_tree_cursor_current_node(&cursor);
            if (!ts_node_is_named(child)) continue;
            TSRange rest = out.back();
            out.back().end_byte = ts_node_start_byte(child);
            out.back().end_point = ts_node_start_point(child);
            rest.start_byte = ts_node_end_byte(child);
            rest.start_point = ts_node_end_point(child);
            out.push_back(rest);
        }
        ts_tree_cursor_delete(&cursor);
        return out;
    }

    // All pieces of a text that has code in the middle of it, wherever the
    // question found one of them: read alone, a piece behind the code would
    // open the quotes that it closes.
    static std::vector<TSRange> joined(TSNode parent, TSNode piece, bool with_children) {
        std::vector<TSRange> out;
        TSTreeCursor cursor = ts_tree_cursor_new(parent);
        for (bool more = ts_tree_cursor_goto_first_child(&cursor); more; more = ts_tree_cursor_goto_next_sibling(&cursor)) {
            const TSNode child = ts_tree_cursor_current_node(&cursor);
            if (ts_node_symbol(child) != ts_node_symbol(piece)) continue;
            const std::vector<TSRange> ranges = pieces(child, with_children);
            out.insert(out.end(), ranges.begin(), ranges.end());
        }
        ts_tree_cursor_delete(&cursor);
        return out;
    }

    void shift(std::vector<TSRange>& ranges, const Query::Offset& by) const {
        const auto moved = [&](TSPoint at, int lines, int columns) {
            text::Position place = position(at);
            place.line += lines;
            place.column = std::max(place.column + columns, 0);
            return m_layer.text.offset(place);
        };
        TSRange& first = ranges.front();
        TSRange& last = ranges.back();
        first.start_byte = static_cast<std::uint32_t>(moved(first.start_point, by.start_line, by.start_column));
        first.start_point = point(m_layer.text.position(first.start_byte));
        last.end_byte = static_cast<std::uint32_t>(moved(last.end_point, by.end_line, by.end_column));
        last.end_point = point(m_layer.text.position(last.end_byte));
    }

    struct Part {
        Region region;
        std::uint32_t pattern = 0;
    };

    const Query& m_query;
    const Layer& m_layer;
    NodeText m_words;
    Surroundings m_around;
    std::vector<Part> m_found;
    std::set<std::pair<std::uint32_t, const void*>> m_joined; // question and the text around the pieces
};

} // namespace

std::vector<Region> regions(const Layer& layer, std::uint32_t from, std::uint32_t to) {
    if (!layer.grammar.embedded || !layer.tree) return {};
    return Finder(layer.grammar.embedded, layer).find(from, to);
}

std::vector<Region> whole_regions(const Layer& layer) {
    if (!layer.grammar.whole || !layer.tree) return {};
    std::vector<Region> parts = Finder(layer.grammar.whole, layer).find(0, static_cast<std::uint32_t>(layer.text.size()));
    std::erase_if(parts, [](const Region& part) { return !part.grammar; });
    std::ranges::sort(parts, {}, &Region::start);
    std::vector<Region> out;
    for (Region& part : parts) {
        const auto same = std::ranges::find(out, part.grammar, &Region::grammar);
        if (same == out.end()) {
            part.is_whole = true;
            out.push_back(std::move(part));
        } else if (part.start() >= same->end()) {
            same->ranges.insert(same->ranges.end(), part.ranges.begin(), part.ranges.end());
        }
    }
    return out;
}

} // namespace guoi::syntax
