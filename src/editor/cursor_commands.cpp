#include "editor/cursor_commands.hpp"

#include "editor/brackets.hpp"
#include "editor/moves.hpp"
#include "editor/same_words.hpp"
#include "editor/words.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

// With more, every key would have to change more places than anybody can check.
constexpr std::size_t kMostCursors = 10000;

void set(Pane& pane, std::vector<Cursor> cursors, Screen::Reveal reveal = Screen::Reveal::nearest) {
    pane.act([&] {
        pane.run.stop();
        pane.document.set_cursors(std::move(cursors));
    }, reveal);
}

Cursor word_around(const Pane& pane, const Cursor& cursor) {
    const text::Position place = pane.text().position(cursor.head);
    const WordRange word = word_at(pane.layout.line(place.line).bytes(), place.column);
    const std::size_t start = pane.text().line_start(place.line);
    return {start + static_cast<std::size_t>(word.from), start + static_cast<std::size_t>(word.to)};
}

bool select_words(Pane& pane) {
    std::vector<Cursor> cursors = pane.document.cursors();
    if (std::none_of(cursors.begin(), cursors.end(), [](const Cursor& cursor) { return cursor.empty(); })) return false;
    for (Cursor& cursor : cursors) {
        if (cursor.empty()) cursor = word_around(pane, cursor);
    }
    set(pane, std::move(cursors), Screen::Reveal::exact);
    return true;
}

bool taken(const std::vector<Cursor>& cursors, std::size_t place) {
    return std::any_of(cursors.begin(), cursors.end(), [place](const Cursor& cursor) { return cursor.from() <= place && place < cursor.to(); });
}

// The next bigger piece: what the language says, else the word, the line, all.
text::Range bigger(const Pane& pane, text::Range range) {
    const text::Range known = pane.syntax.grow(range);
    if (known.start <= range.start && known.end >= range.end && !(known == range)) return known;
    const std::string& line = pane.layout.line(range.start.line).bytes();
    if (range.start.line == range.end.line) {
        const WordRange word = word_at(line, range.start.column);
        if (word.from <= range.start.column && word.to >= range.end.column && word.to - word.from > range.end.column - range.start.column) return {{range.start.line, word.from}, {range.start.line, word.to}};
        const int first = pane.layout.line(range.start.line).indent();
        const int last = pane.layout.line(range.start.line).size();
        if (first < range.start.column || last > range.end.column) return {{range.start.line, std::min(first, range.start.column)}, {range.start.line, last}};
    }
    return {{0, 0}, pane.text().position(pane.text().size())};
}

} // namespace

void add_next_match(Pane& pane) {
    if (select_words(pane)) return;
    const std::optional<Wanted> wanted = selected_words(pane);
    if (!wanted) return;
    std::vector<Cursor> cursors = pane.document.cursors();
    // From the last one to the end, then from the start: the first that is free.
    const std::size_t end = cursors.back().to();
    std::optional<std::size_t> place = next_place(pane.text(), *wanted, end, pane.text().size());
    for (std::size_t from = 0; !place && from < end;) {
        const std::optional<std::size_t> next = next_place(pane.text(), *wanted, from, end);
        if (!next) return;
        if (!taken(cursors, *next)) place = next;
        from = *next + wanted->words.size();
    }
    if (!place || cursors.size() >= kMostCursors) return;
    cursors.push_back({*place, *place + wanted->words.size()});
    set(pane, std::move(cursors));
    pane.screen.reveal(pane.text().position(*place), Screen::Reveal::nearest);
}

void select_all_matches(Pane& pane) {
    select_words(pane);
    const std::optional<Wanted> wanted = selected_words(pane);
    if (!wanted) return;
    std::vector<Cursor> cursors;
    for (const std::size_t place : places_in(pane.text().str(), *wanted)) {
        if (cursors.size() == kMostCursors) break;
        cursors.push_back({place, place + wanted->words.size()});
    }
    if (!cursors.empty()) set(pane, std::move(cursors), Screen::Reveal::none);
}

void add_cursor(Pane& pane, bool above) {
    std::vector<Cursor> cursors = pane.document.cursors();
    std::vector<Cursor> more;
    for (const Cursor& cursor : cursors) {
        const Cursor next = moved_caret(pane, {cursor.head, cursor.head, cursor.wanted_cell}, above ? Motion::up : Motion::down, false);
        if (pane.text().line_at(next.head) != pane.text().line_at(cursor.head)) more.push_back(next);
    }
    if (more.empty()) return;
    const text::Position edge = pane.text().position(above ? more.front().head : more.back().head);
    cursors.insert(cursors.end(), more.begin(), more.end());
    set(pane, std::move(cursors));
    pane.screen.reveal(edge, Screen::Reveal::nearest);
}

void grow_selection(Pane& pane) {
    const std::vector<Cursor> before = pane.document.cursors();
    std::vector<Cursor> cursors = before;
    for (Cursor& cursor : cursors) {
        const text::Range range = bigger(pane, {pane.text().position(cursor.from()), pane.text().position(cursor.to())});
        cursor = {pane.text().offset(range.start), pane.text().offset(range.end)};
    }
    if (pane.grown.empty() || !same_places(pane.grown.back(), before)) pane.grown = {before};
    set(pane, std::move(cursors), Screen::Reveal::none);
    pane.grown.push_back(pane.document.cursors());
}

void shrink_selection(Pane& pane) {
    if (pane.grown.size() < 2 || !same_places(pane.grown.back(), pane.document.cursors())) return;
    pane.grown.pop_back();
    set(pane, pane.grown.back(), Screen::Reveal::none);
}

void go_to_bracket(Pane& pane) {
    std::vector<Cursor> cursors = pane.document.cursors();
    for (Cursor& cursor : cursors) {
        const text::Position at = pane.text().position(cursor.head);
        const std::optional<BracketPair> pair = brackets_at(pane, at);
        if (!pair) continue;
        // From inside to inside, and from outside to outside.
        const auto& [first, second] = *pair;
        const bool at_first = at == first.start || at == first.end;
        const text::Position target = at_first ? (at == first.end ? second.start : second.end) : (at == second.start ? first.end : first.start);
        cursor.anchor = cursor.head = pane.text().offset(target);
    }
    set(pane, std::move(cursors));
}

} // namespace guoi::editor
