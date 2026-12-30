#include "editor/line_blocks.hpp"

#include "editor/places.hpp"

#include <algorithm>

namespace guoi::editor {

std::vector<LineBlock> touched_lines(const Pane& pane) {
    std::vector<LineBlock> out;
    for (const Cursor& cursor : pane.document.cursors()) {
        const text::Position from = pane.text().position(cursor.from());
        const text::Position to = pane.text().position(cursor.to());
        LineBlock block{from.line, to.line > from.line && to.column == 0 ? to.line - 1 : to.line};
        if (const syntax::Fold* part = pane.layout.folding().at(block.last)) block.last = std::min(part->last_line, pane.text().line_count() - 1);
        if (!out.empty() && block.first <= out.back().last + 1) out.back().last = std::max(out.back().last, block.last);
        else out.push_back(block);
    }
    return out;
}

void change_lines(Pane& pane, std::vector<text::Edit> edits) {
    edits = in_order(std::move(edits), pane.text().size());
    if (edits.empty()) return;
    const Moves moves(edits);
    std::vector<Cursor> after = pane.document.cursors();
    for (Cursor& cursor : after) {
        if (cursor.empty()) {
            cursor = {moves(cursor.head), moves(cursor.head)};
            continue;
        }
        const bool line_start = pane.text().position(cursor.from()).column == 0;
        const std::size_t from = moves(cursor.from(), line_start ? Stick::before : Stick::behind);
        const std::size_t to = std::max(from, moves(cursor.to(), Stick::before));
        cursor = cursor.head > cursor.anchor ? Cursor{from, to} : Cursor{to, from};
    }
    pane.change(std::move(edits), std::move(after));
}

} // namespace guoi::editor
