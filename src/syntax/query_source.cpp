#include "syntax/query_source.hpp"

#include <algorithm>

namespace guoi::syntax {

namespace {

// The byte behind the text that starts with the quote at `at`.
std::size_t behind_text(std::string_view source, std::size_t at) {
    for (++at; at < source.size() && source[at] != '"'; ++at) {
        if (source[at] == '\\') ++at;
    }
    return std::min(at + 1, source.size());
}

bool blank(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
bool opens(char c) { return c == '(' || c == '['; }
bool closes(char c) { return c == ')' || c == ']'; }

bool part_of_name(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
}

std::size_t behind_blanks(std::string_view source, std::size_t at) {
    while (at < source.size() && blank(source[at])) ++at;
    return at;
}

std::size_t behind_name(std::string_view source, std::size_t at) {
    while (at < source.size() && part_of_name(source[at])) ++at;
    return at;
}

// The byte behind the bracket that closes the one at `at`.
std::size_t behind_brackets(std::string_view source, std::size_t at) {
    int depth = 0;
    while (at < source.size()) {
        const char c = source[at];
        if (c == ';') {
            at = std::min(source.find('\n', at), source.size());
            continue;
        }
        at = c == '"' ? behind_text(source, at) : at + 1;
        if (opens(c)) ++depth;
        if (closes(c) && --depth == 0) return at;
    }
    return at;
}

// The byte behind what belongs to the node that ends at `at`: "+ @name @other".
std::size_t behind_its_names(std::string_view source, std::size_t at) {
    while (true) {
        const std::size_t next = behind_blanks(source, at);
        if (next == source.size()) return at;
        if (source[next] == '@') at = behind_name(source, next + 1);
        else if (source[next] == '*' || source[next] == '+' || source[next] == '?') at = next + 1;
        else return at;
    }
}

// The first node of a pattern, when its name stands for a group and something
// is asked about its inside. In "((type (name)) (#eq? ...))" that is "(type ...)".
std::optional<std::pair<std::size_t, std::size_t>> unchecked_group(std::string_view pattern,
                                                                  const std::function<bool(std::string_view)>& is_group) {
    std::size_t at = 0;
    while (at < pattern.size() && pattern[at] == '(') {
        const std::size_t name = behind_blanks(pattern, at + 1);
        if (name == pattern.size()) break;
        if (pattern[name] == '(') {
            at = name;
            continue;
        }
        const std::size_t end = behind_name(pattern, name);
        const std::size_t inside = behind_blanks(pattern, end);
        const bool asks_more = inside < pattern.size() && pattern[inside] != ')' && pattern[end] != '/';
        if (!asks_more || !is_group(pattern.substr(name, end - name))) break;
        return std::pair(at, behind_its_names(pattern, behind_brackets(pattern, at)));
    }
    return std::nullopt;
}

} // namespace

std::vector<std::pair<std::size_t, std::size_t>> patterns_of(std::string_view source) {
    std::vector<std::pair<std::size_t, std::size_t>> out;
    int depth = 0;
    std::size_t at = 0;
    while (at < source.size()) {
        const char c = source[at];
        const std::size_t from = at;
        if (c == ';') {
            at = std::min(source.find('\n', at), source.size());
            continue;
        }
        at = c == '"' ? behind_text(source, at) : at + 1;
        if (blank(c)) continue;
        // "@name", "*", "+" and "?" at the outside go with the pattern before them.
        if (depth == 0 && (opens(c) || c == '"')) out.emplace_back(from, at);
        if (opens(c)) ++depth;
        if (closes(c)) depth = std::max(depth - 1, 0);
        if (!out.empty()) out.back().second = at;
    }
    return out;
}

std::optional<std::pair<std::size_t, std::size_t>> pattern_around(std::string_view source, std::size_t at) {
    for (const auto& pattern : patterns_of(source)) {
        if (at < pattern.second) return pattern;
    }
    return std::nullopt;
}

std::string with_groups_checked(std::string_view source, const std::function<bool(std::string_view)>& is_group) {
    std::string out;
    std::size_t copied = 0;
    for (const auto& [from, to] : patterns_of(source)) {
        const auto group = unchecked_group(source.substr(from, to - from), is_group);
        if (!group) continue;
        out += source.substr(copied, from + group->first - copied);
        out += "(_ ";
        out += source.substr(from + group->first, group->second - group->first);
        out += ")";
        copied = from + group->second;
    }
    out += source.substr(copied);
    return out;
}

} // namespace guoi::syntax
