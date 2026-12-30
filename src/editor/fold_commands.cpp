#include "editor/fold_commands.hpp"

#include "editor/bars.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <optional>

namespace guoi::editor {

using syntax::Fold;

namespace {

void move_carets_out(Pane& pane) {
    const Layout& layout = pane.layout;
    std::vector<Cursor> cursors = pane.document.cursors();
    bool moved = false;
    for (Cursor& cursor : cursors) {
        const int line = pane.text().line_at(cursor.head);
        if (!layout.folding().hides(line)) continue;
        const int shown = layout.row(layout.row_of_line(line)).line;
        cursor.anchor = cursor.head = pane.text().line_end(shown);
        moved = true;
    }
    if (moved) pane.act([&] { pane.document.set_cursors(std::move(cursors)); }, Screen::Reveal::none);
    platform::repaint();
}

// Everything that can be folded: what the language says, and whole functions.
std::vector<Fold> all_parts(const Pane& pane) {
    std::vector<Fold> out = pane.syntax.folds();
    for (const Bar& bar : bars(pane.syntax.symbols(), {}, pane.text(), {0, pane.text().line_count()})) out.push_back(bar.whole);
    std::erase_if(out, [](const Fold& part) { return part.last_line <= part.first_line; });
    std::sort(out.begin(), out.end(), [](const Fold& a, const Fold& b) { return a.first_line != b.first_line ? a.first_line < b.first_line : a.last_line > b.last_line; });
    out.erase(std::unique(out.begin(), out.end(), [](const Fold& a, const Fold& b) { return a.first_line == b.first_line; }), out.end());
    return out;
}

} // namespace

void fold_part(Pane& pane, Fold part) {
    // What the pointer touches stays under it. The part may begin above the
    // window: then its first line comes to the top.
    const std::optional<Screen::Held> top = pane.screen.hold_top();
    pane.layout.fold(part);
    move_carets_out(pane);
    if (top) pane.screen.put_back(*top);
}

void toggle_part(Pane& pane, Fold part) {
    if (!pane.layout.folding().at(part.first_line)) return fold_part(pane, part);
    pane.layout.unfold(part.first_line);
    platform::repaint();
}

void fold_here(Pane& pane) {
    const std::vector<Fold> parts = all_parts(pane);
    std::vector<Fold> chosen;
    for (const Cursor& cursor : pane.document.cursors()) {
        const int line = pane.text().line_at(cursor.head);
        std::optional<Fold> smallest;
        for (const Fold& part : parts) {
            const bool around = part.first_line <= line && line <= part.last_line && !pane.layout.folding().at(part.first_line);
            if (around && (!smallest || part.last_line - part.first_line <= smallest->last_line - smallest->first_line)) smallest = part;
        }
        if (smallest) chosen.push_back(*smallest);
    }
    pane.keep_place([&] {
        for (const Fold& part : chosen) pane.layout.fold(part);
        move_carets_out(pane);
    });
    pane.screen.reveal(pane.caret(), Screen::Reveal::nearest);
}

void unfold_here(Pane& pane) {
    pane.keep_place([&] {
        for (const Cursor& cursor : pane.document.cursors()) pane.layout.unfold(pane.text().line_at(cursor.head));
    });
    pane.screen.reveal(pane.caret(), Screen::Reveal::nearest);
    platform::repaint();
}

void fold_all(Pane& pane) {
    pane.keep_place([&] {
        pane.layout.fold_all(all_parts(pane));
        move_carets_out(pane);
    });
}

void unfold_all(Pane& pane) {
    pane.keep_place([&] { pane.layout.unfold_all(); });
    platform::repaint();
}

} // namespace guoi::editor
