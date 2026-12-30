#include "editor/brackets.hpp"

#include "editor/pairs.hpp"

#include <algorithm>
#include <string>

namespace guoi::editor {

namespace {

// Two windows full of code are far less than this, and it is read at every move.
constexpr std::size_t kFar = 50000;

BracketPair pair_of(const text::Text& text, std::size_t first, std::size_t second) {
    const auto one = [&](std::size_t place) { return text::Range{text.position(place), text.position(place + 1)}; };
    return {one(first), one(second)};
}

std::optional<std::size_t> closing_after(const text::Text& text, std::size_t place, char opening, char closing) {
    const std::string after = text.slice(place, std::min(place + kFar, text.size()));
    int open = 0;
    for (std::size_t at = 0; at < after.size(); ++at) {
        if (after[at] == opening) ++open;
        if (after[at] == closing && --open == 0) return place + at;
    }
    return std::nullopt;
}

std::optional<std::size_t> opening_before(const text::Text& text, std::size_t place, char opening, char closing) {
    const std::size_t start = place > kFar ? place - kFar : 0;
    const std::string before = text.slice(start, place + 1);
    int open = 0;
    for (std::size_t at = before.size(); at-- > 0;) {
        if (before[at] == closing) ++open;
        if (before[at] == opening && --open == 0) return start + at;
    }
    return std::nullopt;
}

std::optional<BracketPair> pair_from(const text::Text& text, std::size_t place) {
    const std::string sign = text.slice(place, place + 1);
    if (sign.empty() || is_quote(sign.front())) return std::nullopt;
    if (const char closing = closing_of(sign.front()); closing != '\0') {
        const auto end = closing_after(text, place, sign.front(), closing);
        return end ? std::optional(pair_of(text, place, *end)) : std::nullopt;
    }
    if (const char opening = opening_of(sign.front()); opening != '\0') {
        const auto start = opening_before(text, place, opening, sign.front());
        return start ? std::optional(pair_of(text, *start, place)) : std::nullopt;
    }
    return std::nullopt;
}

} // namespace

std::optional<BracketPair> brackets_at(const Pane& pane, text::Position at) {
    if (auto known = pane.syntax.brackets(at)) return known;
    // A language that is read properly knows about brackets in texts and
    // comments. For all others counting them is the best there is.
    if (!pane.syntax.language().parser.empty()) return std::nullopt;
    const std::size_t place = pane.text().offset(at);
    if (auto after = pair_from(pane.text(), place)) return after;
    return place > 0 ? pair_from(pane.text(), place - 1) : std::nullopt;
}

} // namespace guoi::editor
