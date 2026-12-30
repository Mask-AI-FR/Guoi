#include "editor/drawing.hpp"
#include "look/tokens.hpp"

#include <algorithm>
#include <string>

namespace guoi::editor {

using bamboo::div;
using bamboo::Element;
using bamboo::px;

namespace {

look::Color number_colour() { return bamboo::with_alpha(look::tokens().faint, 0.85f); }

// All numbers are one text: they change only when the window scrolls.
void draw_numbers(const Scene& scene, Element& block) {
    const Sizes& sizes = scene.pane.screen.sizes();
    const int current = scene.pane.caret().line;
    const auto width = static_cast<std::size_t>(sizes.numbers / sizes.cell) + 1;
    std::vector<bamboo::TextRun> runs;
    std::string all;
    bool was_current = false;
    for (const Layout::Row& row : scene.rows) {
        std::string number = row.piece == 0 ? std::to_string(row.line + 1) : "";
        number.insert(0, width > number.size() ? width - number.size() : 0, ' ');
        // At the end of a row: at the start of a run it would be drawn as a sign.
        if (&row != &scene.rows.back()) number += '\n';
        const bool is_current = row.line == current;
        if (runs.empty() || is_current != was_current) {
            runs.emplace_back();
            runs.back().color = is_current ? look::tokens().text : number_colour();
        }
        was_current = is_current;
        runs.back().text += number;
        all += number;
    }
    Element out = bamboo::text(all).absolute().left(sizes.numbers - static_cast<float>(width) * sizes.cell).top(sizes.lift);
    out.font_family(look::kCodeFont).text_size(sizes.font).leading(sizes.row / sizes.font).cell_grid(sizes.cell);
    out.text_wrap(bamboo::TextWrap::NoWrap).text_selectable(false).text_color(number_colour()).text_runs(std::move(runs));
    block.child(std::move(out));
}

void draw_bars(const Scene& scene, Element& block) {
    const Pane& pane = scene.pane;
    const Sizes& sizes = pane.screen.sizes();
    const Bar* active = bar_at(scene.bars, pane.caret().line);
    for (const Bar& bar : scene.bars) {
        if (pane.layout.folding().hides(bar.first_line)) continue;
        const int first = pane.layout.row_of_line(bar.first_line);
        const bool to_end = bar.last_line + 1 >= pane.text().line_count();
        const int end = std::max(to_end ? pane.layout.rows() : pane.layout.row_of_line(bar.last_line + 1), first + 1);
        // Only the part near the window: a class can be thousands of rows long.
        const float top = std::max(scene.y_of(first), -sizes.row) + 2;
        const float bottom = std::min(scene.y_of(end), scene.height() + sizes.row) - 2;
        if (bottom <= top) continue;
        const bool here = &bar == active;
        const look::Color colour = here ? look::tokens().here : look::tokens().stem;
        block.child(div().absolute().left(sizes.bar).top(top).w(px(3)).h(px(bottom - top)).rounded(here ? 0.0f : 2.0f).bg(colour));
        if (!here) continue;
        block.child(div().absolute().left(sizes.bar - 3).top(top).w(px(9)).h(px(3)).rounded(1).bg(colour));
        block.child(div().absolute().left(sizes.bar - 3).top(bottom - 3).w(px(9)).h(px(3)).rounded(1).bg(colour));
    }
}

} // namespace

void draw_margin(const Scene& scene, Element& block) {
    // Over the numbers the pointer is an arrow, not the sign for text.
    block.child(div().absolute().left(0).top(0).w(px(scene.pane.screen.sizes().text - 4)).h(px(scene.height())).cursor(bamboo::Cursor::Arrow));
    draw_numbers(scene, block);
    draw_bars(scene, block);
}

} // namespace guoi::editor
