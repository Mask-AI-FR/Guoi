#include "syntax/query.hpp"

#include "syntax/query_source.hpp"

#include <algorithm>
#include <charconv>

namespace guoi::syntax {

namespace {

bool is_plain(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; }

// "^(int|str|float)$" is a list of words. Looking a word up is many times
// quicker than following a pattern, and most conditions are such lists.
std::vector<std::string> plain_words(std::string_view pattern) {
    if (!pattern.starts_with("^(") || !pattern.ends_with(")$")) return {};
    pattern = pattern.substr(2, pattern.size() - 4);
    std::vector<std::string> out(1);
    for (const char c : pattern) {
        if (c == '|') out.emplace_back();
        else if (is_plain(c)) out.back() += c;
        else return {};
    }
    std::ranges::sort(out);
    return out;
}

bool asks_for_pattern(std::string_view name) { return name == "match" || name == "lua-match" || name == "vim-match"; }

int number(std::string_view text) {
    int out = 0;
    std::from_chars(text.data(), text.data() + text.size(), out);
    return out;
}

// Whether the grammar uses this name for a group of nodes.
bool is_group(const TSLanguage* language, std::string_view name) {
    const TSSymbol symbol = ts_language_symbol_for_name(language, name.data(), static_cast<std::uint32_t>(name.size()), true);
    return symbol != 0 && ts_language_symbol_type(language, symbol) == TSSymbolTypeSupertype;
}

// The words at the first node with this name. Nothing when there is none.
std::optional<std::string> words_at(const TSQueryMatch& match, std::uint32_t capture, NodeText& text) {
    for (std::uint16_t i = 0; i < match.capture_count; ++i) {
        if (match.captures[i].index == capture) return std::string(text.of(match.captures[i].node));
    }
    return std::nullopt;
}

} // namespace

Query::Query(const TSLanguage* language, std::string_view theirs, std::string_view ours) {
    // Even an empty question costs tree-sitter a look at the whole grammar.
    if (patterns_of(theirs).empty() && patterns_of(ours).empty()) return;
    const auto group = [language](std::string_view name) { return is_group(language, name); };
    std::string source = with_groups_checked(theirs, group);
    const std::size_t size_of_theirs = source.size();
    source += with_groups_checked(ours, group);
    while (true) {
        std::uint32_t at = 0;
        TSQueryError error = TSQueryErrorNone;
        m_query.reset(ts_query_new(language, source.data(), static_cast<std::uint32_t>(source.size()), &at, &error));
        if (m_query) break;
        // Blanks keep every other pattern where it is. When nothing is left to
        // take out, the source is not a list of patterns at all.
        const auto bad = pattern_around(source, at);
        if (!bad) return;
        m_left_out.push_back(source.substr(bad->first, bad->second - bad->first));
        std::fill(source.begin() + static_cast<std::ptrdiff_t>(bad->first),
                  source.begin() + static_cast<std::ptrdiff_t>(bad->second), ' ');
    }
    for (std::uint32_t i = 0; i < ts_query_capture_count(m_query.get()); ++i) {
        std::uint32_t size = 0;
        const char* name = ts_query_capture_name_for_id(m_query.get(), i, &size);
        m_names.emplace_back(name, size);
    }
    m_extras.resize(ts_query_pattern_count(m_query.get()));
    for (std::uint32_t i = 0; i < m_extras.size(); ++i) {
        read_extras(i);
        if (ts_query_start_byte_for_pattern(m_query.get(), i) < size_of_theirs) m_first_of_ours = i + 1;
    }
}

std::string Query::word(const Step& step) const {
    std::uint32_t size = 0;
    const char* text = step.type == TSQueryPredicateStepTypeCapture
                           ? ts_query_capture_name_for_id(m_query.get(), step.value_id, &size)
                           : ts_query_string_value_for_id(m_query.get(), step.value_id, &size);
    return {text, size};
}

void Query::read_extras(std::uint32_t pattern) {
    std::uint32_t count = 0;
    const Step* steps = ts_query_predicates_for_pattern(m_query.get(), pattern, &count);
    const Step* const end = steps + count;
    while (steps != end) {
        const Step* stop = std::find_if(steps, end, [](const Step& step) { return step.type == TSQueryPredicateStepTypeDone; });
        if (stop != steps && steps->type == TSQueryPredicateStepTypeString) {
            read_one(m_extras[pattern], steps, static_cast<std::size_t>(stop - steps));
        }
        steps = stop == end ? end : stop + 1;
    }
}

void Query::read_one(Extras& extras, const Step* steps, std::size_t count) {
    const std::string name = word(steps[0]);
    if (name == "set!") {
        // (#set! name value) or (#set! @capture name value)
        const std::size_t first = count > 1 && steps[1].type == TSQueryPredicateStepTypeCapture ? 2 : 1;
        if (first < count) extras.settings.emplace_back(word(steps[first]), first + 1 < count ? word(steps[first + 1]) : "");
    } else if (name == "offset!") {
        read_offset(extras, steps, count);
    } else if (auto found = condition(name, steps, count)) {
        extras.conditions.push_back(std::move(*found));
    }
}

void Query::read_offset(Extras& extras, const Step* steps, std::size_t count) {
    if (count != 6) return;
    extras.offset = Offset{number(word(steps[2])), number(word(steps[3])), number(word(steps[4])), number(word(steps[5]))};
}

// Those that compare with a list of words.
std::optional<Query::Condition::Kind> Query::kind_of(std::string_view name) {
    if (name == "any-of" || name == "eq") return Condition::Kind::one_of;
    if (name == "has-ancestor") return Condition::Kind::inside;
    if (name == "has-parent") return Condition::Kind::directly_inside;
    return std::nullopt;
}

// "any-not-eq?" is "eq" with two words in front of it. Gives back what is left.
std::string_view Query::take_beginnings(std::string_view name, Condition& out) {
    name.remove_suffix(1);
    if (name.starts_with("any-") && name != "any-of") {
        out.any = true;
        name.remove_prefix(4);
    }
    if (name.starts_with("not-")) {
        out.is_not = true;
        name.remove_prefix(4);
    }
    return name;
}

void Query::take_pattern(const std::string& source, bool is_lua, Condition& out) {
    out.words = plain_words(source);
    if (!out.words.empty()) return;
    out.kind = Condition::Kind::fits;
    out.pattern = is_lua ? Pattern::lua(source) : Pattern::regular(source);
}

// Nothing for conditions nobody here knows: the pattern then counts without
// them. A colour too many is easier to live with than a file without colours.
std::optional<Query::Condition> Query::condition(std::string_view name, const Step* steps, std::size_t count) const {
    if (count < 2 || steps[1].type != TSQueryPredicateStepTypeCapture || !name.ends_with('?')) return std::nullopt;
    Condition out;
    name = take_beginnings(name, out);
    out.capture = steps[1].value_id;
    for (std::size_t i = 2; i < count; ++i) out.words.push_back(word(steps[i]));
    if (name == "eq" && count == 3 && steps[2].type == TSQueryPredicateStepTypeCapture) {
        out.kind = Condition::Kind::same_as;
        out.other = steps[2].value_id;
        return out;
    }
    if (asks_for_pattern(name) && count == 3) {
        take_pattern(word(steps[2]), name == "lua-match", out);
        return out;
    }
    const std::optional<Condition::Kind> kind = kind_of(name);
    if (!kind) return std::nullopt;
    out.kind = *kind;
    std::ranges::sort(out.words);
    return out;
}

bool Query::holds(const TSQueryMatch& match, NodeText& text, Surroundings& around) const {
    return std::ranges::all_of(m_extras[match.pattern_index].conditions,
                               [&](const Condition& condition) { return holds(condition, match, text, around); });
}

bool Query::holds(const Condition& condition, const TSQueryMatch& match, NodeText& text, Surroundings& around) const {
    std::optional<std::string> other;
    if (condition.kind == Condition::Kind::same_as) {
        other = words_at(match, condition.other, text);
        if (!other) return true;
    }
    bool asked = false;
    for (std::uint16_t i = 0; i < match.capture_count; ++i) {
        if (match.captures[i].index != condition.capture) continue;
        const TSNode node = match.captures[i].node;
        const bool fits = other ? text.of(node) == *other : node_fits(condition, node, text, around);
        if (condition.any && fits != condition.is_not) return true;
        if (!condition.any && fits == condition.is_not) return false;
        asked = true;
    }
    // A condition about something that is not there says nothing against the rest.
    return !condition.any || !asked;
}

bool Query::node_fits(const Condition& condition, TSNode node, NodeText& text, Surroundings& around) {
    const auto listed = [&](std::string_view word) {
        return std::binary_search(condition.words.begin(), condition.words.end(), word, std::less<>());
    };
    switch (condition.kind) {
    case Condition::Kind::one_of: return listed(text.of(node));
    case Condition::Kind::fits:
        // A pattern nobody could read fits nothing: a missing colour goes
        // unnoticed, a wrong one everywhere does not.
        return condition.pattern && condition.pattern->fits(text.of(node));
    case Condition::Kind::directly_inside: {
        const TSNode parent = around.parent(node);
        return !ts_node_is_null(parent) && listed(ts_node_type(parent));
    }
    case Condition::Kind::inside:
        return std::ranges::any_of(around.of(node), [&](TSNode outer) { return listed(ts_node_type(outer)); });
    case Condition::Kind::same_as: return false; // compared by the caller
    }
    return false;
}

std::optional<std::string_view> Query::setting(std::uint32_t pattern, std::string_view name) const {
    for (const auto& [key, value] : m_extras[pattern].settings) {
        if (key == name) return value;
    }
    return std::nullopt;
}

std::optional<Query::Offset> Query::offset(std::uint32_t pattern) const { return m_extras[pattern].offset; }

} // namespace guoi::syntax
