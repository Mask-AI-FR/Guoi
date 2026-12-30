#include "editor/drawing.hpp"
#include "look/tokens.hpp"

#include <algorithm>

namespace guoi::editor {

namespace {

using bamboo::div;
using bamboo::px;
using Level = Mark::Level;

constexpr float kLine = 6; // height of the box the underline is drawn in

look::Color colour_of(Level level) {
    switch (level) {
    case Level::error: return look::tokens().error;
    case Level::warning: return look::tokens().warning;
    case Level::info: return look::tokens().info;
    case Level::hint: break;
    }
    return look::tokens().faint;
}

// Serious ones look like a mistake in a letter; advice only gets dots.
bamboo::ShapePaint underline(Level level) {
    bamboo::ShapePaint out;
    out.kind = bamboo::ShapeKind::Underline;
    out.fill = colour_of(level);
    out.thickness = 1.1f;
    out.sides = level == Level::hint || level == Level::info ? 2 : 0;
    return out;
}

void draw_mark(const Scene& scene, const Mark& mark, bamboo::Element& body, float inset) {
    const Screen& screen = scene.pane.screen;
    const Sizes& sizes = screen.sizes();
    for (const RowPart& part : row_parts(scene, mark.range.start, mark.range.end)) {
        const Layout::Row& row = scene.rows[static_cast<std::size_t>(part.row - scene.first_row)];
        // Over several lines: only under words, not under the spaces before them.
        const Line& line = scene.pane.layout.line(row.line);
        const int indent = row.piece == 0 ? line.cell_of(line.indent()) : row.indent;
        const int from = std::max(part.from, std::min(indent, part.to));
        const int to = std::max(part.to, from + 1); // a missing sign has no width of its own
        const float left = std::max(inset + static_cast<float>(from) * sizes.cell - screen.scroll_x(), 0.0f);
        const float right = std::min(inset + static_cast<float>(to) * sizes.cell - screen.scroll_x(), scene.width);
        if (right <= left || (part.goes_on && line.size() == 0)) continue;
        body.child(div().absolute().left(left).top(scene.y_of(part.row) + sizes.row - kLine).w(px(right - left)).h(px(kLine)).shape(underline(mark.level)));
    }
}

} // namespace

void draw_marks(const Scene& scene, bamboo::Element& body, float inset) {
    if (scene.rows.empty()) return;
    const int first = scene.rows.front().line;
    const int last = scene.rows.back().line;
    std::vector<const Mark*> seen;
    for (const Mark& mark : scene.pane.marks.all()) {
        if (mark.range.start.line > last) break;
        if (mark.range.end.line >= first) seen.push_back(&mark);
    }
    // The worst comes last, so that it lies on top.
    std::stable_sort(seen.begin(), seen.end(), [](const Mark* a, const Mark* b) { return a->level > b->level; });
    for (const Mark* mark : seen) draw_mark(scene, *mark, body, inset);
}

} // namespace guoi::editor
