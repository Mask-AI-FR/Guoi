#include "editor/same_words.hpp"

#include "editor/words.hpp"
#include "text/columns.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

constexpr std::size_t kLongest = 200;       // longer selections are not looked for
constexpr std::size_t kAtOnce = 256 * 1024; // bytes read in one go
constexpr std::size_t kStart = 4096;        // see places_in()

bool letter_at(std::string_view text, std::size_t at) { return at < text.size() && is_word_letter(text::decode(text, at).codepoint); }

bool letter_before(std::string_view text, std::size_t at) {
    if (at == 0) return false;
    return letter_at(text, static_cast<std::size_t>(text::previous_character(text, static_cast<int>(at))));
}

bool stands_alone(std::string_view text, std::size_t from, std::size_t to) { return !letter_before(text, from) && !letter_at(text, to); }

} // namespace

std::optional<Wanted> selected_words(const Pane& pane) {
    const Cursor& cursor = pane.main_cursor();
    if (cursor.empty() || cursor.to() - cursor.from() > kLongest) return std::nullopt;
    const text::Position start = pane.text().position(cursor.from());
    const text::Position end = pane.text().position(cursor.to());
    if (start.line != end.line) return std::nullopt;
    const std::string& line = pane.layout.line(start.line).bytes();
    const std::string words = line.substr(static_cast<std::size_t>(start.column), static_cast<std::size_t>(end.column - start.column));
    if (words.find_first_not_of(" \t") == std::string::npos) return std::nullopt;
    const WordRange word = word_at(line, start.column);
    return Wanted{words, word.from == start.column && word.to == end.column && letter_at(line, static_cast<std::size_t>(start.column))};
}

std::vector<std::size_t> places_in(std::string_view text, const Wanted& wanted, std::size_t from, std::size_t to) {
    std::vector<std::size_t> out;
    const std::size_t size = wanted.words.size();
    if (size == 0) return out;
    // Starts at a round number: in "aaaa" the places of "aa" depend on where one
    // begins, and must not jump when the window moves sideways.
    const std::size_t before = from > size ? from - size : 0;
    for (std::size_t at = text.find(wanted.words, before - before % kStart); at < std::min(to, text.size());) {
        const std::size_t end = at + size;
        const bool taken = !wanted.whole || stands_alone(text, at, end);
        if (taken && end >= from) out.push_back(at);
        at = text.find(wanted.words, taken ? end : at + 1);
    }
    return out;
}

std::optional<std::size_t> next_place(const text::Text& text, const Wanted& wanted, std::size_t from, std::size_t to) {
    to = std::min(to, text.size());
    while (from < to) {
        // A little more on both sides, so that no word is cut in two.
        const std::size_t start = text.line_start(text.line_at(from));
        const std::size_t end = text.line_end(text.line_at(std::min(from + kAtOnce, text.size())));
        for (const std::size_t place : places_in(text.slice(start, end), wanted, from - start)) {
            if (start + place >= to) return std::nullopt;
            if (start + place >= from) return start + place;
        }
        from = end + 1;
    }
    return std::nullopt;
}

} // namespace guoi::editor
