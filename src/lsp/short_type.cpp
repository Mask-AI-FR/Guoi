#include "lsp/short_type.hpp"

#include <algorithm>
#include <cctype>
#include <cstddef>

namespace guoi::lsp {

namespace {

constexpr std::size_t kNone = std::string_view::npos;
constexpr std::string_view kFence = "```";

bool is_space(char c) { return c == ' ' || c == '\n' || c == '\t' || c == '\r'; }
bool in_word(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_' || c == '$'; }

// The first place outside of all brackets where `found(place)` is true.
template <class Found>
std::size_t outside_brackets(std::string_view words, const Found& found) {
    int depth = 0;
    for (std::size_t at = 0; at < words.size(); ++at) {
        if (depth == 0 && found(at)) return at;
        const char c = words[at];
        const bool arrow = c == '>' && at > 0 && (words[at - 1] == '-' || words[at - 1] == '=');
        if (c == '(' || c == '[' || c == '{' || c == '<') ++depth;
        else if ((c == ')' || c == ']' || c == '}' || c == '>') && !arrow) depth = std::max(0, depth - 1);
    }
    return kNone;
}

std::string_view first_of_several(std::string_view signature) {
    while (!signature.empty() && is_space(signature.front())) signature.remove_prefix(1);
    return signature.substr(0, outside_brackets(signature, [signature](std::size_t at) { return signature[at] == '\n'; }));
}

std::string single_spaced(std::string_view words) {
    std::string out;
    for (const char c : words) {
        if (!is_space(c)) out += c;
        else if (!out.empty() && out.back() != ' ') out += ' ';
    }
    if (out.ends_with(' ')) out.pop_back();
    return out;
}

// "(property)", as a note at the beginning or the end: one or two plain words.
bool is_note(std::string_view words) {
    if (words.size() < 3 || words.front() != '(' || words.back() != ')') return false;
    const std::string_view inside = words.substr(1, words.size() - 2);
    return std::all_of(inside.begin(), inside.end(), [](char c) { return (c >= 'a' && c <= 'z') || c == ' '; });
}

void drop_notes(std::string_view& words) {
    // clangd says "[2 overloads]" of a name with several forms.
    if (words.starts_with('[') && words.ends_with(" overloads]")) words = words.substr(1, words.size() - 2);
    if (const std::size_t end = words.find(") "); end != kNone && is_note(words.substr(0, end + 1))) words.remove_prefix(end + 2);
    if (const std::size_t begin = words.rfind(" ("); begin != kNone && is_note(words.substr(begin + 1))) words = words.substr(0, begin);
}

// "class Item" says no more about "Item" than the list does already.
bool only_names(std::string_view words, std::string_view label) {
    const std::size_t at = label.empty() ? kNone : words.find(" " + std::string(label));
    const std::size_t end = at + 1 + label.size();
    return at != kNone && (end == words.size() || !in_word(words[end]));
}

} // namespace

std::string in_one_line(std::string_view signature) {
    const std::string line = single_spaced(first_of_several(signature));
    std::string_view words = line;
    drop_notes(words);
    return std::string(words);
}

std::string type_in(std::string_view signature, std::string_view label) {
    const std::string line = in_one_line(signature);
    const std::string_view words = line;
    // Go puts no sign in front of what comes back.
    constexpr std::string_view kGo = "func(";
    if (words.starts_with(kGo)) {
        const std::string_view after = words.substr(kGo.size() - 1);
        const std::size_t end = outside_brackets(after, [](std::size_t at) { return at > 0; });
        return end == kNone ? std::string() : single_spaced(after.substr(end));
    }
    const std::size_t sign = outside_brackets(words, [words](std::size_t at) { return words.substr(at, 2) == "->" || words.substr(at, 2) == ": "; });
    if (sign != kNone) return single_spaced(words.substr(sign + 2));
    return only_names(words, label) ? std::string() : line;
}

std::string first_code(std::string_view markdown) {
    if (!markdown.starts_with(kFence)) return {};
    const std::size_t begin = markdown.find('\n');
    if (begin == kNone) return {};
    const std::string_view code = markdown.substr(begin + 1);
    return std::string(code.substr(0, code.find(kFence)));
}

} // namespace guoi::lsp
