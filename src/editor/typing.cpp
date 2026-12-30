#include "editor/typing.hpp"

#include "editor/batch.hpp"
#include "editor/indent.hpp"
#include "editor/moves.hpp"
#include "editor/pairs.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <optional>

namespace guoi::editor {

namespace {

using text::Position;
using Kind = TypingRun::Kind;

std::string_view bytes_after(const std::string& line, int column) { return std::string_view(line).substr(std::min(static_cast<std::size_t>(column), line.size())); }
std::string_view bytes_before(const std::string& line, int column) { return std::string_view(line).substr(0, static_cast<std::size_t>(column)); }

char closing_for(const Pane& pane, char sign) { return pane.options.close_brackets ? closing_of(sign) : '\0'; }

// A bracket or a quote goes around what is selected, which stays selected.
// Every other sign takes its place.
void put_over_selected(const Pane& pane, Batch& batch, const Cursor& cursor, char sign) {
    const std::string typed(1, sign);
    const std::size_t size = cursor.to() - cursor.from();
    const char closing = closing_for(pane, sign);
    if (closing == '\0') return batch.put(cursor.from(), size, typed);
    const bool forward = cursor.head > cursor.anchor;
    batch.put(cursor.from(), size, typed + pane.text().slice(cursor.from(), cursor.to()) + closing, {forward ? 1 : 1 + size, forward ? 1 + size : 1});
}

// A closing bracket at the start of a line stands under the line it closes.
// Nothing when the sign is none, or when it stands there already.
std::optional<std::string> indent_under_opening(const Pane& pane, std::size_t place, std::string_view before, char sign) {
    if (opening_of(sign) == '\0' || before.empty() || indent_of(before).size() != before.size()) return std::nullopt;
    bool found = false;
    std::string indent = indent_of_opening(pane, place, sign, found);
    if (!found || indent == before) return std::nullopt;
    return indent;
}

// One typed sign at one cursor. True when a closing sign was put in with it.
bool put_sign(Pane& pane, Batch& batch, const Cursor& cursor, char sign) {
    if (!cursor.empty()) {
        put_over_selected(pane, batch, cursor, sign);
        return false;
    }
    const char closing = closing_for(pane, sign);
    const std::string typed(1, sign);
    const std::size_t place = cursor.head;
    if (pane.closers.has(place) && pane.text().slice(place, place + 1) == typed) {
        batch.stay({place + 1, place + 1});
        return false;
    }
    const Position at = pane.text().position(place);
    const std::string& line = pane.layout.line(at.line).bytes();
    const std::string_view before = bytes_before(line, at.column);
    const bool remembered = pane.document.cursors().size() <= Closers::kMostAtOnce;
    if (closing != '\0' && remembered && closes_itself(sign, before, bytes_after(line, at.column), in_words(pane, at))) {
        batch.put(place, 0, typed + closing, {1, 1});
        return true;
    }
    if (const std::optional<std::string> indent = indent_under_opening(pane, place, before, sign)) {
        batch.put(place - before.size(), before.size(), *indent + sign);
        return false;
    }
    batch.put(place, 0, typed);
    return false;
}

void put_enter(Pane& pane, Batch& batch, const Cursor& cursor) {
    const Position start = pane.text().position(cursor.from());
    const Position end = pane.text().position(cursor.to());
    const std::string& first = pane.layout.line(start.line).bytes();
    const std::string_view before = bytes_before(first, start.column);
    const std::string_view after = bytes_after(pane.layout.line(end.line).bytes(), end.column);
    const std::string indent(indent_of(before));
    const std::size_t spaces = indent_of(after).size();
    const Opened opened = opened_by(pane, start, before, after);
    std::string inserted = "\n" + indent + (opened.deeper ? indent_step(pane.options) : "");
    const std::size_t caret = inserted.size();
    if (opened.closes) inserted += "\n" + indent;
    std::size_t from = cursor.from();
    std::size_t to = cursor.to() + spaces;
    // A line with only its indent is left empty: spaces nobody sees are noise.
    if (cursor.empty() && !before.empty() && indent.size() == before.size() && spaces == after.size()) from -= before.size();
    batch.put(from, to - from, std::move(inserted), {caret, caret});
}

// How many bytes Backspace takes: a whole step of the indent, a pair of empty
// brackets (then `after` is one), or a letter with its accents.
int backspace_size(const Pane& pane, Position place, int& after) {
    const Line& line = pane.layout.line(place.line);
    const std::string_view before = bytes_before(line.bytes(), place.column);
    const std::string_view rest = bytes_after(line.bytes(), place.column);
    if (indent_of(before).size() == before.size() && before.back() == ' ') {
        const int cell = line.cell_of(place.column);
        const int step = std::max(pane.options.tab_size, 1);
        const int target = std::max((cell - 1) / step * step, 0);
        int column = place.column;
        while (column > 0 && before[static_cast<std::size_t>(column) - 1] == ' ' && line.cell_of(column) > target) --column;
        return place.column - column;
    }
    const char closing = closing_of(before.back());
    after = pane.options.close_brackets && closing != '\0' && !rest.empty() && rest.front() == closing ? 1 : 0;
    return place.column - text::previous_character(line.bytes(), place.column);
}

void put_backspace(Pane& pane, Batch& batch, const Cursor& cursor, bool word) {
    if (!cursor.empty()) return batch.put(cursor.from(), cursor.to() - cursor.from(), "");
    if (cursor.head == 0) return batch.stay(cursor);
    const Position place = pane.text().position(cursor.head);
    if (word) {
        const std::size_t start = moved_caret(pane, cursor, Motion::word_left, false).head;
        return batch.put(start, cursor.head - start, "");
    }
    if (place.column == 0) return batch.put(cursor.head - 1, 1, "");
    int after = 0;
    const auto size = static_cast<std::size_t>(backspace_size(pane, place, after));
    batch.put(cursor.head - size, size + static_cast<std::size_t>(after), "");
}

void put_delete(Pane& pane, Batch& batch, const Cursor& cursor, bool word) {
    if (!cursor.empty()) return batch.put(cursor.from(), cursor.to() - cursor.from(), "");
    if (cursor.head >= pane.text().size()) return batch.stay(cursor);
    const Position place = pane.text().position(cursor.head);
    const Line& line = pane.layout.line(place.line);
    if (word) return batch.put(cursor.head, moved_caret(pane, cursor, Motion::word_right, false).head - cursor.head, "");
    if (place.column >= line.size()) return batch.put(cursor.head, 1, "");
    int end = text::next_character(line.bytes(), place.column);
    if (place.column < line.indent() && line.bytes()[static_cast<std::size_t>(place.column)] == ' ') {
        const int step = std::max(pane.options.tab_size, 1);
        const int target = (line.cell_of(place.column) / step + 1) * step;
        while (end < line.indent() && line.bytes()[static_cast<std::size_t>(end)] == ' ' && line.cell_of(end) < target) ++end;
    }
    batch.put(cursor.head, static_cast<std::size_t>(end - place.column), "");
}

template <class Put>
void at_every_cursor(Pane& pane, Kind kind, Put put) {
    Batch batch;
    const std::vector<Cursor> cursors = pane.document.cursors();
    for (const Cursor& cursor : cursors) put(batch, cursor);
    batch.run(pane, kind);
}

} // namespace

void type_text(Pane& pane, std::string_view typed) {
    if (typed.empty()) return;
    pane.act([&] {
        const bool sign = typed.size() == 1;
        std::vector<bool> closed;
        at_every_cursor(pane, typed == " " ? Kind::spaces : Kind::letters, [&](Batch& batch, const Cursor& cursor) {
            if (sign) closed.push_back(put_sign(pane, batch, cursor, typed.front()));
            else batch.put(cursor.from(), cursor.to() - cursor.from(), std::string(typed));
        });
        const std::vector<Cursor>& cursors = pane.document.cursors();
        std::vector<std::size_t> closings;
        for (std::size_t i = 0; i < closed.size() && cursors.size() == closed.size(); ++i) {
            if (closed[i]) closings.push_back(cursors[i].head);
        }
        pane.closers.add(closings);
        if (pane.owner.on_typed) pane.owner.on_typed(typed);
    });
}

void put_text(Pane& pane, std::string_view text) {
    pane.act([&] {
        at_every_cursor(pane, Kind::none, [&](Batch& batch, const Cursor& cursor) { batch.put(cursor.from(), cursor.to() - cursor.from(), std::string(text)); });
    });
}

void press_enter(Pane& pane) {
    pane.act([&] {
        at_every_cursor(pane, Kind::none, [&](Batch& batch, const Cursor& cursor) { put_enter(pane, batch, cursor); });
        if (pane.owner.on_typed) pane.owner.on_typed("\n");
    });
}

void press_backspace(Pane& pane, bool word) {
    pane.act([&] {
        at_every_cursor(pane, word ? Kind::none : Kind::removal, [&](Batch& batch, const Cursor& cursor) { put_backspace(pane, batch, cursor, word); });
    });
}

void press_delete(Pane& pane, bool word) {
    pane.act([&] {
        at_every_cursor(pane, word ? Kind::none : Kind::removal, [&](Batch& batch, const Cursor& cursor) { put_delete(pane, batch, cursor, word); });
    });
}

void press_tab(Pane& pane) {
    const std::vector<Cursor>& cursors = pane.document.cursors();
    if (std::any_of(cursors.begin(), cursors.end(), [](const Cursor& cursor) { return !cursor.empty(); })) return indent_lines(pane);
    pane.act([&] {
        at_every_cursor(pane, Kind::none, [&](Batch& batch, const Cursor& cursor) {
            const Position place = pane.text().position(cursor.head);
            const int step = std::max(pane.options.tab_size, 1);
            const int cell = pane.layout.line(place.line).cell_of(place.column);
            batch.put(cursor.head, 0, pane.options.tabs ? "\t" : std::string(static_cast<std::size_t>(step - cell % step), ' '));
        });
    });
}

} // namespace guoi::editor
