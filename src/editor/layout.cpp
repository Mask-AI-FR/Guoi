#include "editor/layout.hpp"

#include "text/columns.hpp"

#include <algorithm>

namespace guoi::editor {

Layout::Layout(text::Text text) : m_text(std::move(text)) {}

const Layout::Kept& Layout::kept(int number) const {
    const auto known = m_lines.find(number);
    if (known != m_lines.end()) return known->second;
    Kept fresh{Line(m_text.line(number), m_tab_size), {}};
    fresh.pieces = pieces_of(fresh.line, m_width);
    return m_lines.emplace(number, std::move(fresh)).first->second;
}

const Line& Layout::line(int number) const { return kept(number).line; }

int Layout::rows() const {
    const int all = full_row(m_text.line_count());
    return m_hidden.empty() ? all : all - m_hidden.back().rows_through;
}

const Layout::Hidden* Layout::hiding(int line) const {
    const auto after = std::partition_point(m_hidden.begin(), m_hidden.end(), [line](const Hidden& part) { return part.first_line < line; });
    return after == m_hidden.begin() ? nullptr : &*std::prev(after);
}

int Layout::row_of_line(int line) const {
    line = std::clamp(line, 0, m_text.line_count() - 1);
    const Hidden* part = hiding(line);
    if (!part) return full_row(line);
    if (line > part->last_line) return full_row(line) - part->rows_through;
    return row_of_line(part->first_line);
}

Layout::Row Layout::row(int number) const {
    number = std::clamp(number, 0, std::max(rows() - 1, 0));
    const auto after = std::partition_point(m_hidden.begin(), m_hidden.end(), [number](const Hidden& part) { return part.next_row <= number; });
    const int full = after == m_hidden.begin() ? number : number + std::prev(after)->rows_through;
    const RowCounts::Place place = m_counts.empty() ? RowCounts::Place{full, 0} : m_counts.at(full);
    const Kept& found = kept(place.line);
    const std::vector<int>& starts = found.pieces.starts;
    Row out;
    out.line = place.line;
    out.piece = std::min(place.piece, static_cast<int>(starts.size()));
    out.to = found.line.size();
    if (starts.empty()) return out;
    const auto piece = static_cast<std::size_t>(out.piece);
    out.last = piece == starts.size();
    if (!out.last) out.to = starts[piece];
    if (piece == 0) return out;
    out.from = starts[piece - 1];
    out.first_cell = found.line.cell_of(out.from);
    out.indent = found.pieces.indent;
    return out;
}

Layout::Spot Layout::spot(text::Position place) const {
    if (const Hidden* part = hiding(place.line); part && place.line <= part->last_line) {
        place = {part->first_line, m_text.line_count() > part->first_line ? line(part->first_line).size() : 0};
    }
    const Kept& found = kept(place.line);
    const int cell = found.line.cell_of(place.column);
    const std::vector<int>& starts = found.pieces.starts;
    const auto after = std::upper_bound(starts.begin(), starts.end(), place.column);
    const int piece = static_cast<int>(after - starts.begin());
    const int first_row = row_of_line(place.line);
    if (piece == 0) return {first_row, cell};
    return {first_row + piece, cell - found.line.cell_of(*std::prev(after)) + found.pieces.indent};
}

text::Position Layout::place(int number, float cell, bool nearest) const {
    if (number < 0) return {0, 0};
    if (number >= rows()) return m_text.position(m_text.size());
    const Row at = row(number);
    const Line& shown = line(at.line);
    const float inside = std::max(cell - static_cast<float>(at.indent), 0.0f);
    int column = std::clamp(shown.column_at(static_cast<float>(at.first_cell) + inside, nearest), at.from, at.to);
    // The end of a piece is also the start of the next one, where the caret would jump to.
    if (!at.last && column == at.to) column = std::max(text::previous_character(shown.bytes(), column), at.from);
    return {at.line, column};
}

void Layout::set_shape(int tab_size, int width) {
    if (tab_size == m_tab_size && width == m_width) return;
    m_tab_size = tab_size;
    m_width = width;
    m_lines.clear();
    m_counts.clear();
    if (m_width > 0) m_counts.assign(count(0, m_text.line_count() - 1));
    hide();
}

// Rows of the lines from `first` to `last`. Nearly all lines are short enough at
// a glance; only the others are measured.
std::vector<int> Layout::count(int first, int last) const {
    std::vector<int> out;
    out.reserve(static_cast<std::size_t>(last - first + 1));
    const bool few = last - first < 100; // these are kept: they are drawn next
    std::size_t most = 0; // cells the line may take, never fewer than it does
    const auto pieces = [&](int number) {
        return few ? kept(number).pieces.starts.size() : pieces_of(Line(m_text.line(number), m_tab_size), m_width).starts.size();
    };
    const auto finish = [&] {
        const bool fits = most <= static_cast<std::size_t>(m_width);
        out.push_back(fits ? 1 : static_cast<int>(pieces(first + static_cast<int>(out.size()))) + 1);
        most = 0;
    };
    m_text.each_block(m_text.line_start(first), m_text.line_end(last), [&](std::string_view block) {
        while (!block.empty()) {
            const std::size_t end = std::min(block.find('\n'), block.size());
            const auto tabs = static_cast<std::size_t>(std::count(block.begin(), block.begin() + static_cast<std::ptrdiff_t>(end), '\t'));
            most += end + tabs * static_cast<std::size_t>(m_tab_size - 1);
            if (end == block.size()) break;
            finish();
            block.remove_prefix(end + 1);
        }
    });
    finish();
    return out;
}

void Layout::follow_counts(const std::vector<text::Change>& changes) {
    // First only the number of lines, then, with the final text at hand, the
    // rows of those that changed.
    std::vector<syntax::Fold> touched;
    for (const text::Change& change : changes) {
        const int added = change.new_end.line - change.old_end.line;
        for (syntax::Fold& range : touched) {
            if (range.first_line > change.old_end.line) range.first_line += added;
            else range.first_line = std::min(range.first_line, change.start.line);
            if (range.last_line >= change.old_end.line) range.last_line += added;
        }
        const int lines = change.new_end.line - change.start.line + 1;
        m_counts.replace(change.start.line, change.old_end.line - change.start.line + 1, std::vector<int>(static_cast<std::size_t>(lines), 1));
        touched.push_back({change.start.line, change.new_end.line});
    }
    const int last_line = m_text.line_count() - 1;
    std::sort(touched.begin(), touched.end(), [](const syntax::Fold& a, const syntax::Fold& b) { return a.first_line < b.first_line; });
    int next = 0; // Undo of a typed word is many edits in one line, which can be a megabyte long: each is counted once.
    for (const syntax::Fold& range : touched) {
        const int first = std::clamp(range.first_line, next, last_line + 1);
        const int last = std::min(range.last_line, last_line);
        if (last < first) continue;
        m_counts.replace(first, last - first + 1, count(first, last));
        next = last + 1;
    }
}

void Layout::changed(const text::Text& now, const std::vector<text::Change>& changes) {
    m_text = now;
    m_lines.clear();
    m_folding.follow(changes);
    if (!m_counts.empty()) follow_counts(changes);
    hide();
}

void Layout::hide() {
    m_hidden.clear();
    int through = 0;
    for (const syntax::Fold& part : m_folding.outer()) {
        const int last = std::min(part.last_line, m_text.line_count() - 1);
        if (last <= part.first_line) continue;
        const int next = full_row(part.first_line + 1);
        const int rows = full_row(last + 1) - next;
        m_hidden.push_back({part.first_line, last, next - through, through + rows});
        through += rows;
    }
}

void Layout::fold(syntax::Fold part) {
    m_folding.fold(part);
    hide();
}

void Layout::unfold(int first_line) {
    m_folding.unfold(first_line);
    hide();
}

void Layout::unfold_all() {
    m_folding.clear();
    hide();
}

void Layout::fold_all(const std::vector<syntax::Fold>& parts) {
    for (const syntax::Fold& part : parts) m_folding.fold(part);
    hide();
}

bool Layout::reveal(int line) {
    if (!m_folding.reveal(line)) return false;
    hide();
    return true;
}

void Layout::refresh_folds(const std::vector<syntax::Fold>& known) {
    if (m_folding.empty()) return;
    m_folding.refresh(known);
    hide();
}

} // namespace guoi::editor
