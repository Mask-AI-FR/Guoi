#include "editor/moves.hpp"

#include "editor/words.hpp"
#include "text/columns.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

using text::Position;

// A caret never stands in a folded part: it goes on behind it, or back to the
// end of the line that hides it.
Position out_of_fold(const Layout& layout, Position place, bool forward) {
    if (!layout.folding().hides(place.line)) return place;
    const int row = layout.row_of_line(place.line);
    if (forward && row + 1 < layout.rows()) return {layout.row(row + 1).line, 0};
    const int line = layout.row(row).line;
    return {line, layout.line(line).size()};
}

Position step(const Pane& pane, Position place, Motion motion) {
    const Line& line = pane.layout.line(place.line);
    const bool forward = motion == Motion::right || motion == Motion::word_right;
    if (forward && place.column >= line.size()) {
        if (place.line + 1 >= pane.text().line_count()) return place;
        return out_of_fold(pane.layout, {place.line + 1, 0}, true);
    }
    if (!forward && place.column == 0) {
        if (place.line == 0) return place;
        return out_of_fold(pane.layout, {place.line - 1, pane.layout.line(place.line - 1).size()}, false);
    }
    switch (motion) {
    case Motion::left: return {place.line, text::previous_character(line.bytes(), place.column)};
    case Motion::right: return {place.line, text::next_character(line.bytes(), place.column)};
    case Motion::word_left: return {place.line, word_left(line.bytes(), place.column)};
    default: return {place.line, word_right(line.bytes(), place.column)};
    }
}

// First to the first word, then to the start of the line; the other way from there.
Position line_start(const Pane& pane, Position place) {
    const Layout::Row row = pane.layout.row(pane.layout.spot(place).row);
    if (row.piece > 0 && place.column > row.from) return {row.line, row.from};
    const int word = pane.layout.line(place.line).indent();
    return {place.line, place.column == word ? 0 : word};
}

Position line_end(const Pane& pane, Position place) {
    const int number = pane.layout.spot(place).row;
    const Layout::Row row = pane.layout.row(number);
    const Position end = pane.layout.place(number, 1e9f);
    if (!row.last && place != end) return end;
    return {place.line, pane.layout.line(place.line).size()};
}

int rows_of(const Pane& pane, Motion motion) {
    const int page = std::max(static_cast<int>(pane.screen.height() / pane.screen.sizes().row) - 2, 1);
    switch (motion) {
    case Motion::up: return -1;
    case Motion::down: return 1;
    case Motion::page_up: return -page;
    default: return page;
    }
}

Cursor over_rows(const Pane& pane, const Cursor& cursor, int rows) {
    const Layout::Spot spot = pane.layout.spot(pane.text().position(cursor.head));
    const int cell = cursor.wanted_cell >= 0 ? cursor.wanted_cell : spot.cell;
    const int row = spot.row + rows;
    // Past the first or last row: to the very start or end, which is where
    // somebody who keeps pressing the key wants to be.
    if (row < 0 && spot.row == 0) return {cursor.anchor, 0, cell};
    if (row >= pane.layout.rows() && spot.row == pane.layout.rows() - 1) return {cursor.anchor, pane.text().size(), cell};
    const Position place = pane.layout.place(std::clamp(row, 0, pane.layout.rows() - 1), static_cast<float>(cell));
    return {cursor.anchor, pane.text().offset(place), cell};
}

} // namespace

Cursor moved_caret(const Pane& pane, const Cursor& cursor, Motion motion, bool select) {
    const Position place = pane.text().position(cursor.head);
    Cursor out = cursor;
    switch (motion) {
    case Motion::left: case Motion::right: case Motion::word_left: case Motion::word_right: {
        const bool only_collapse = !select && !cursor.empty() && (motion == Motion::left || motion == Motion::right);
        out.head = only_collapse ? (motion == Motion::left ? cursor.from() : cursor.to()) : pane.text().offset(step(pane, place, motion));
        break;
    }
    case Motion::line_start: out.head = pane.text().offset(line_start(pane, place)); break;
    case Motion::line_end: out.head = pane.text().offset(line_end(pane, place)); break;
    case Motion::text_start: out.head = 0; break;
    case Motion::text_end: out.head = pane.text().size(); break;
    default: {
        out = over_rows(pane, cursor, rows_of(pane, motion));
        if (!select) out.anchor = out.head;
        return out;
    }
    }
    if (!select) out.anchor = out.head;
    out.wanted_cell = -1;
    return out;
}

void move_carets(Pane& pane, Motion motion, bool select) {
    pane.act([&] {
        std::vector<Cursor> cursors = pane.document.cursors();
        for (Cursor& cursor : cursors) cursor = moved_caret(pane, cursor, motion, select);
        pane.run.stop();
        pane.document.set_cursors(std::move(cursors));
    });
    // The text moves with the caret, so that it stays at the same height.
    if (motion != Motion::page_up && motion != Motion::page_down) return;
    const float rows = static_cast<float>(rows_of(pane, motion)) * pane.screen.sizes().row;
    pane.screen.scroll_y_to(std::max(pane.screen.scroll_y() + rows, 0.0f));
}

} // namespace guoi::editor
