#include "editor/brackets.hpp"
#include "editor/drawing.hpp"
#include "editor/same_words.hpp"
#include "look/tokens.hpp"

#include <bamboo/core/frame.hpp>

#include <algorithm>

namespace guoi::editor {

namespace {

using bamboo::RectPaint;
using text::Position;

// What can be seen of one row, in bytes of the text.
struct Seen {
    int row = 0;
    std::size_t line_start = 0;
    std::size_t from = 0;
    std::size_t to = 0;
};

Seen seen_of(const Scene& scene, int number) {
    constexpr int kShort = 512; // bytes: not worth a closer look
    const Layout::Row& row = scene.rows[static_cast<std::size_t>(number - scene.first_row)];
    int from = row.from;
    int to = row.to;
    if (to - from > kShort) {
        const Line& line = scene.pane.layout.line(row.line);
        const float cell = scene.pane.screen.sizes().cell;
        const float left = static_cast<float>(row.first_cell - row.indent) + scene.pane.screen.scroll_x() / cell;
        from = std::clamp(line.column_at(left, false), row.from, row.to);
        to = std::clamp(line.column_at(left + scene.width / cell, true), from, row.to);
    }
    const std::size_t start = scene.pane.text().line_start(row.line);
    return {number, start, start + static_cast<std::size_t>(from), start + static_cast<std::size_t>(to)};
}

// Row by row, only what is in the window: a line can be a megabyte long and
// hold what is looked for a hundred thousand times.
template <class Visit>
void each_seen(const Scene& scene, Visit visit) {
    for (int row = scene.first_row; row < scene.end_row(); ++row) visit(seen_of(scene, row));
}

std::pair<std::size_t, std::size_t> ends_of(const Cursor& cursor) { return {cursor.from(), cursor.to()}; }
std::pair<std::size_t, std::size_t> ends_of(const Found& found) { return {found.from, found.to}; }

// Those of `ranges`, which are in the order of the text, that touch what is seen.
template <class Range, class Visit>
void each_in(const Seen& seen, const std::vector<Range>& ranges, Visit visit) {
    auto next = std::partition_point(ranges.begin(), ranges.end(), [&](const Range& one) { return ends_of(one).second < seen.from; });
    for (; next != ranges.end() && ends_of(*next).first <= seen.to; ++next) visit(*next);
}

// Collects coloured boxes behind parts of the text.
class Boxes {
public:
    explicit Boxes(const Scene& scene) : m_scene(scene), m_sizes(scene.pane.screen.sizes()) {}

    void row(int row, look::Color colour) { m_out.push_back({{0, m_scene.y_of(row), m_scene.width, m_sizes.row}, colour}); }

    void range(Position from, Position to, look::Color colour) {
        for (const RowPart& part : row_parts(m_scene, from, to)) add(part.row, static_cast<float>(part.from), static_cast<float>(part.to), colour);
    }

    // The part of a range that is in one row.
    void part(const Seen& seen, const Found& range, look::Color colour) { add(seen.row, cell_of(seen, range.from), cell_of(seen, range.to), colour); }

    // Of a selection one also sees that the line break is in it.
    void selected(const Seen& seen, const Cursor& cursor) {
        const Layout::Row& row = row_of(seen);
        const bool goes_on = row.last && cursor.to() > seen.line_start + static_cast<std::size_t>(row.to);
        add(seen.row, cell_of(seen, cursor.from()), cell_of(seen, cursor.to()) + (goes_on ? 0.6f : 0.0f), look::tokens().select);
    }

    // A place without letters, such as the start of a line, still has to be seen.
    void spot(const Seen& seen, std::size_t place, look::Color colour) {
        const Layout::Row& row = row_of(seen);
        if (place == seen.line_start + static_cast<std::size_t>(row.to) && !row.last) return; // it is the start of the next row
        const float cell = cell_of(seen, place);
        add(seen.row, cell - 1 / m_sizes.cell, cell + 1 / m_sizes.cell, colour);
    }

    std::vector<RectPaint> done() { return std::move(m_out); }

private:
    [[nodiscard]] const Layout::Row& row_of(const Seen& seen) const { return m_scene.rows[static_cast<std::size_t>(seen.row - m_scene.first_row)]; }

    // Of a place outside the row, the nearest end of it.
    [[nodiscard]] float cell_of(const Seen& seen, std::size_t place) const {
        const Layout::Row& row = row_of(seen);
        const auto column = static_cast<int>(std::max(place, seen.line_start) - seen.line_start);
        return static_cast<float>(m_scene.pane.layout.line(row.line).cell_of(std::clamp(column, row.from, row.to)) - row.first_cell + row.indent);
    }

    void add(int row, float from, float to, look::Color colour) {
        const float left = std::max(from * m_sizes.cell - m_scene.pane.screen.scroll_x(), -2.0f);
        const float right = std::min(to * m_sizes.cell - m_scene.pane.screen.scroll_x(), m_scene.width);
        if (right > left) m_out.push_back({{m_sizes.text + left, m_scene.y_of(row), right - left, m_sizes.row}, colour});
    }

    const Scene& m_scene;
    const Sizes& m_sizes;
    std::vector<RectPaint> m_out;
};

// What the find bar looks for. The place the cursor is at has a colour of its own.
void add_found(const Scene& scene, Boxes& boxes) {
    if (!scene.pane.find_bar.open) return;
    const Found here{scene.pane.main_cursor().from(), scene.pane.main_cursor().to()};
    each_seen(scene, [&](const Seen& seen) {
        each_in(seen, scene.pane.finding.places().list, [&](const Found& place) {
            const look::Color colour = place == here ? look::tokens().found_now : look::tokens().found;
            if (place.from == place.to) boxes.spot(seen, place.from, colour);
            else boxes.part(seen, place, colour);
        });
    });
}

bool is_found(const Pane& pane, const Cursor& cursor) { return pane.find_bar.open && pane.finding.at(cursor).has_value(); }

void add_selections(const Scene& scene, Boxes& boxes) {
    each_seen(scene, [&](const Seen& seen) {
        each_in(seen, scene.pane.document.cursors(), [&](const Cursor& cursor) {
            if (!cursor.empty() && !is_found(scene.pane, cursor)) boxes.selected(seen, cursor);
        });
    });
}

void add_caret_line(const Scene& scene, Boxes& boxes) {
    // With text selected the band would only make the selection harder to see.
    if (scene.pane.document.cursors().size() != 1 || !scene.pane.main_cursor().empty()) return;
    const int line = scene.pane.caret().line;
    for (int row = scene.first_row; row < scene.end_row(); ++row) {
        if (scene.rows[static_cast<std::size_t>(row - scene.first_row)].line == line) boxes.row(row, look::tokens().band);
    }
}

bool is_selected(const Pane& pane, std::size_t from) {
    const std::vector<Cursor>& cursors = pane.document.cursors();
    const auto cursor = std::partition_point(cursors.begin(), cursors.end(), [from](const Cursor& one) { return one.from() < from; });
    return cursor != cursors.end() && cursor->from() == from && !cursor->empty();
}

void add_same_words(const Scene& scene, Boxes& boxes) {
    const std::optional<Wanted> wanted = selected_words(scene.pane);
    if (!wanted || is_found(scene.pane, scene.pane.main_cursor())) return;
    each_seen(scene, [&](const Seen& seen) {
        const std::string& line = scene.pane.layout.line(scene.rows[static_cast<std::size_t>(seen.row - scene.first_row)].line).bytes();
        for (const std::size_t place : places_in(line, *wanted, seen.from - seen.line_start, seen.to - seen.line_start)) {
            const std::size_t from = seen.line_start + place;
            if (!is_selected(scene.pane, from)) boxes.part(seen, {from, from + wanted->words.size()}, look::tokens().same);
        }
    });
}

void add_brackets(const Scene& scene, Boxes& boxes) {
    if (!scene.pane.focused() || scene.pane.document.cursors().size() != 1 || !scene.pane.main_cursor().empty()) return;
    const std::optional<BracketPair> pair = brackets_at(scene.pane, scene.pane.caret());
    if (!pair) return;
    boxes.range(pair->first.start, pair->first.end, look::tokens().pair);
    boxes.range(pair->second.start, pair->second.end, look::tokens().pair);
}

// Where Tab still goes, and the copies that change along.
void add_snippet_places(const Scene& scene, Boxes& boxes) {
    const text::Text& text = scene.pane.text();
    for (const SnippetPlace& place : scene.pane.snippet.places()) {
        if (place.from < place.to) boxes.range(text.position(place.from), text.position(place.to), look::tokens().same);
    }
}

} // namespace

std::vector<RowPart> row_parts(const Scene& scene, Position from, Position to) {
    std::vector<RowPart> out;
    if (scene.rows.empty() || to.line < scene.rows.front().line || from.line > scene.rows.back().line) return out;
    const Layout& layout = scene.pane.layout;
    const Layout::Spot start = layout.spot(from);
    const Layout::Spot end = layout.spot(to);
    for (int row = std::max(start.row, scene.first_row); row <= std::min(end.row, scene.end_row() - 1); ++row) {
        const Layout::Row& at = scene.rows[static_cast<std::size_t>(row - scene.first_row)];
        const int left = row == start.row ? start.cell : at.indent;
        if (row == end.row) out.push_back({row, left, end.cell, false});
        else out.push_back({row, left, layout.line(at.line).cell_of(at.to) - at.first_cell + at.indent, at.last});
    }
    return out;
}

void draw_backgrounds(const Scene& scene, bamboo::Element& block) {
    if (scene.rows.empty()) return;
    Boxes boxes(scene);
    add_caret_line(scene, boxes);
    add_same_words(scene, boxes);
    add_found(scene, boxes);
    add_snippet_places(scene, boxes);
    add_brackets(scene, boxes);
    add_selections(scene, boxes);
    block.child(bamboo::div().absolute().left(0).top(0).w(bamboo::px(scene.width)).h(bamboo::px(scene.height())).paint_rects(boxes.done()));
}

} // namespace guoi::editor
