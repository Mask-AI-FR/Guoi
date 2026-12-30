#include "syntax/directives.hpp"

#include <algorithm>
#include <array>

namespace guoi::syntax {

namespace {

// All that can stand in brackets. A text without its end would go on forever.
constexpr std::size_t kLongestBrackets = 4000;
constexpr std::size_t kLongestCode = 200'000;

// "endif" and the like are "end" with one of these behind it.
constexpr auto kWords = std::to_array<std::string_view>(
    {"addTagHelper", "attribute", "auth", "await", "break", "can", "canany", "cannot", "case", "checked", "class", "code", "component",
     "continue", "csrf", "default", "defer", "disabled", "each", "else", "elseauth", "elsecan", "elseguest", "elseif", "empty", "env",
     "error", "extends", "for", "foreach", "forelse", "fragment", "functions", "guest", "hasSection", "if", "implements", "include",
     "includeFirst", "includeIf", "includeUnless", "includeWhen", "inherits", "inject", "isset", "json", "lang", "layout", "let",
     "livewire", "livewireScripts", "livewireStyles", "loading", "lock", "method", "model", "once", "page", "parent", "php",
     "placeholder", "prepend", "production", "props", "push", "pushOnce", "readonly", "rendermode", "required", "section",
     "sectionMissing", "selected", "session", "show", "slot", "stack", "stop", "style", "switch", "try", "typeparam", "unless", "use",
     "using", "verbatim", "vite", "while", "yield"});

bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
bool in_a_word(char c) { return letter(c) || (c >= '0' && c <= '9') || c == '_' || static_cast<unsigned char>(c) >= 0x80; }

bool is_known(std::string_view word) {
    if (word.starts_with("end")) word.remove_prefix(3);
    return std::ranges::binary_search(kWords, word);
}

// "me@if.example", "@@if" of a page about Laravel, "{@html page}" of Svelte
bool can_stand_behind(char before) { return !in_a_word(before) && before != '@' && before != '{'; }

// @error="...", "@code{name}" in a manual, "@page { margin: 0 }" in a style sheet
bool is_something_else(std::string_view word, std::string_view behind) {
    if (!behind.empty() && (in_a_word(behind.front()) || std::string_view("=-.:").find(behind.front()) != std::string_view::npos)) return true;
    if (word == "code" && behind.starts_with('{')) return true;
    const std::size_t next = std::min(behind.find_first_not_of(" \t"), behind.size());
    return word == "page" && next < behind.size() && (behind[next] == '{' || behind[next] == ':');
}

// The word behind an "@".
struct Word {
    std::string_view letters;
    std::size_t end; // of the word, in the text
};

// Nothing where none can begin, as in a mail address.
std::optional<Word> word_at(std::string_view text, std::size_t at) {
    if (text[at] != '@' || (at > 0 && !can_stand_behind(text[at - 1]))) return std::nullopt;
    std::size_t end = at + 1;
    while (end < text.size() && letter(text[end])) ++end;
    return Word{text.substr(at + 1, end - at - 1), end};
}

// How long "(count($orders) > 3)" is. 0 when it does not close before a line
// that begins with a tag or the next word: then somebody is still typing.
std::size_t brackets(std::string_view text) {
    text = text.substr(0, kLongestBrackets);
    int depth = 0;
    bool begins_line = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (begins_line && (c == '<' || c == '@')) return 0;
        if (c == '\n') begins_line = true;
        else if (c != ' ' && c != '\t' && c != '\r') begins_line = false;
        depth += c == '(' ? 1 : c == ')' ? -1 : 0;
        if (depth == 0) return i + 1;
    }
    return 0;
}

// Where the "{" at `open` is closed again. Nothing when it is not, or too far
// away: somebody is still typing.
std::optional<std::size_t> closing_of(std::string_view text, std::size_t open) {
    const std::size_t stop = std::min(text.size(), open + kLongestCode);
    int depth = 0;
    for (std::size_t i = open; i < stop; ++i) {
        depth += text[i] == '{' ? 1 : text[i] == '}' ? -1 : 0;
        if (depth == 0) return i;
    }
    return std::nullopt;
}

} // namespace

std::optional<Slot> directive_at(std::string_view text, std::size_t at) {
    const std::optional<Word> found = word_at(text, at);
    if (!found) return std::nullopt;
    const auto& [word, end] = *found;
    if (!is_known(word) || is_something_else(word, text.substr(end))) return std::nullopt;
    const std::size_t next = text.find_first_not_of(" \t", end);
    const bool has_brackets = next != std::string_view::npos && text[next] == '(';
    const std::size_t length = has_brackets ? brackets(text.substr(next)) : 0;
    const std::size_t to = length > 0 ? next + length : end;
    return Slot{at, at, to, to, Holds::step};
}

std::optional<Slot> code_at(std::string_view text, std::size_t at) {
    const std::optional<Word> found = word_at(text, at);
    if (!found) return std::nullopt;
    const auto& [word, end] = *found;
    const std::size_t open = word.empty() ? end : std::min(text.find_first_not_of(" \t\r\n", end), text.size());
    // "@{{ name }}" is how Laravel leaves a slot to somebody else.
    const bool is_code = word == "code" || word == "functions" || (word.empty() && !text.substr(open).starts_with("{{"));
    if (!is_code || !text.substr(open).starts_with('{')) return std::nullopt;
    const std::optional<std::size_t> close = closing_of(text, open);
    if (!close) return std::nullopt; // it stays a part of the page
    const bool has_lines = text.substr(open, *close - open).find('\n') != std::string_view::npos; // unlike "@code{name}"
    if (!word.empty() && !has_lines) return std::nullopt;
    return Slot{at, open + 1, *close, *close + 1, Holds::code};
}

} // namespace guoi::syntax
