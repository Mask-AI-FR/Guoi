#include "editor/pairs.hpp"

#include "editor/places.hpp"
#include "editor/words.hpp"
#include "text/columns.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

char32_t last_of(std::string_view text) {
    if (text.empty()) return 0;
    return text::decode(text, static_cast<std::size_t>(text::previous_character(text, static_cast<int>(text.size())))).codepoint;
}

// f"", rb'' and the like: the letters belong to the string.
bool is_string_prefix(std::string_view before) {
    const std::size_t start = before.find_last_not_of("bBfFrRuU");
    const std::string_view letters = before.substr(start == std::string_view::npos ? 0 : start + 1);
    if (letters.empty() || letters.size() > 2) return false;
    return start == std::string_view::npos || !is_word_letter(last_of(before.substr(0, start + 1)));
}

} // namespace

bool is_quote(char sign) { return sign == '"' || sign == '\'' || sign == '`'; }

char closing_of(char opening) {
    switch (opening) {
    case '(': return ')';
    case '[': return ']';
    case '{': return '}';
    default: return is_quote(opening) ? opening : '\0';
    }
}

char opening_of(char closing) {
    switch (closing) {
    case ')': return '(';
    case ']': return '[';
    case '}': return '{';
    default: return '\0';
    }
}

bool closes_itself(char opening, std::string_view before, std::string_view after, bool in_words) {
    if (in_words || closing_of(opening) == '\0') return false;
    const char next = after.empty() ? ' ' : after.front();
    const bool room = std::string_view(" \t)]};:.,=>").find(next) != std::string_view::npos;
    if (!is_quote(opening)) return room || is_quote(next);
    if (!room || (!before.empty() && before.back() == opening)) return false;
    return !is_word_letter(last_of(before)) || is_string_prefix(before);
}

void Closers::add(const std::vector<std::size_t>& places) {
    if (places.size() > kMostAtOnce) return;
    m_places.insert(m_places.end(), places.begin(), places.end());
    // Only the last ones matter, some brackets inside each other at all cursors.
    // An old one is a sign like any other by now.
    constexpr std::size_t kMost = 8 * kMostAtOnce;
    if (m_places.size() > kMost) m_places.erase(m_places.begin(), m_places.end() - static_cast<std::ptrdiff_t>(kMost / 2));
}

bool Closers::has(std::size_t place) const { return std::find(m_places.begin(), m_places.end(), place) != m_places.end(); }

void Closers::follow(const std::vector<text::Change>& changes) {
    // So many changes come from many cursors, which have no such signs, or from
    // outside. Following each would cost more than a key press may.
    if (changes.size() > kMostAtOnce) return m_places.clear();
    for (const text::Change& change : changes) {
        if (m_places.empty()) return;
        std::erase_if(m_places, [&change](std::size_t place) { return place >= change.at && place < change.at + change.removed; });
        for (std::size_t& place : m_places) place = moved(place, change, Stick::behind);
    }
}

} // namespace guoi::editor
