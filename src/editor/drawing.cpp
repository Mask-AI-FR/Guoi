#include "editor/drawing.hpp"

#include "editor/row_text.hpp"
#include "look/widgets.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <string>

namespace guoi::editor {

using bamboo::div;
using bamboo::Element;
using bamboo::px;

namespace {

// Letters are drawn inside a box that starts here, so that text scrolled to the
// left goes under the numbers, and the caret at the first letter is whole.
constexpr float kInset = 2;

std::string hidden_lines(const syntax::Fold& part) {
    const int count = part.last_line - part.first_line;
    return std::to_string(count) + (count == 1 ? " line" : " lines");
}

Element draw_letters(const Scene& scene, int row, int caret_row) {
    const Pane& pane = scene.pane;
    const Sizes& sizes = pane.screen.sizes();
    const Layout::Row& at = scene.rows[static_cast<std::size_t>(row - scene.first_row)];
    const Unfinished* unfinished = scene.composing && row == caret_row ? &scene.composing->word : nullptr;
    const int from = static_cast<int>(pane.screen.scroll_x() / sizes.cell);
    const int to = from + static_cast<int>(scene.width / sizes.cell) + 2;
    RowText content = row_text(pane.layout.line(at.line), at, pane.syntax.line(at.line), from, to, unfinished);
    if (content.text.empty()) return {};
    Element out = bamboo::text(content.text).absolute();
    out.left(kInset + static_cast<float>(content.cell) * sizes.cell - pane.screen.scroll_x()).top(scene.y_of(row) + sizes.lift);
    out.font_family(look::kCodeFont).text_size(sizes.font).leading(sizes.row / sizes.font).cell_grid(sizes.cell);
    out.text_wrap(bamboo::TextWrap::NoWrap).text_selectable(false).text_color(look::tokens().text).text_runs(std::move(content.runs));
    return out;
}

void draw_carets(const Scene& scene, Element& body) {
    Pane& pane = scene.pane;
    if (!pane.focused() || !pane.ui->caret_visible()) return;
    const Sizes& sizes = pane.screen.sizes();
    for (const Cursor& cursor : pane.document.cursors()) {
        Layout::Spot spot = pane.layout.spot(pane.text().position(cursor.head));
        if (spot.row < scene.first_row || spot.row >= scene.end_row()) continue;
        if (scene.composing && &cursor == &pane.main_cursor()) spot.cell += text::cell_of_byte(scene.composing->word.text, scene.composing->caret, 1);
        const float x = kInset + static_cast<float>(spot.cell) * sizes.cell - pane.screen.scroll_x() - 1;
        if (x < 0) continue;
        body.child(div().absolute().left(x).top(scene.y_of(spot.row) + 1).w(px(2)).h(px(sizes.row - 3)).bg(look::tokens().here));
    }
}

void draw_fold_buttons(const Scene& scene, Element& body) {
    const Pane& pane = scene.pane;
    if (pane.layout.folding().empty()) return;
    for (int row = scene.first_row; row < scene.end_row(); ++row) {
        const Layout::Row& at = scene.rows[static_cast<std::size_t>(row - scene.first_row)];
        const syntax::Fold* part = at.last ? pane.layout.folding().at(at.line) : nullptr;
        if (!part) continue;
        const bamboo::Rect box = fold_button(pane, at.line);
        Element button = div().absolute().left(box.x - pane.screen.sizes().text + kInset).top(scene.y_of(row) + 2);
        button.w(px(box.w)).h(px(box.h)).rounded(5).bg(look::tokens().raise).flex_row().items_center().justify_center().cursor(bamboo::Cursor::Hand);
        button.child(look::label(hidden_lines(*part), look::tokens().soft, look::kSmallText));
        body.child(std::move(button));
    }
}

} // namespace

bamboo::Rect fold_button(const Pane& pane, int line) {
    const syntax::Fold* part = pane.layout.folding().at(line);
    if (!part) return {};
    const Sizes& sizes = pane.screen.sizes();
    const bamboo::Rect end = pane.screen.rect_of({line, pane.layout.line(line).size()});
    const float width = 14 + static_cast<float>(hidden_lines(*part).size()) * 6.4f;
    return {end.x + sizes.cell, end.y + 2, width, sizes.row - 4};
}

Scene scene_of(Pane& pane) {
    Scene scene{pane, std::max(pane.screen.first_row() - Screen::kSpareRows, 0), {}, {}, pane.screen.area().w, composing(pane)};
    if (scene.width <= 0) scene.width = pane.ui ? pane.ui->width() : 0;
    const int end = std::min(pane.screen.last_row() + Screen::kSpareRows + 1, pane.layout.rows());
    for (int row = scene.first_row; row < end; ++row) {
        scene.rows.push_back(pane.layout.row(row));
        if (scene.rows.back().last) pane.screen.seen(pane.layout.line(scene.rows.back().line).cells());
    }
    if (scene.rows.empty()) return scene;
    scene.bars = bars(pane.syntax.symbols(), pane.syntax.folds(), pane.text(), scene.rows.front().line, scene.rows.back().line);
    return scene;
}

Element draw_rows(const Scene& scene) {
    const Sizes& sizes = scene.pane.screen.sizes();
    Element block = div().absolute().left(0).top(scene.pane.screen.top_of(scene.first_row)).w(px(scene.width)).h(px(scene.height()));
    draw_backgrounds(scene, block);
    draw_margin(scene, block);
    Element body = div().absolute().left(sizes.text - kInset).top(0).w(px(std::max(scene.width - sizes.text + kInset, 0.0f))).h(px(scene.height())).clip();
    const int caret_row = scene.composing ? scene.pane.layout.spot(scene.pane.caret()).row : -1;
    for (int row = scene.first_row; row < scene.end_row(); ++row) {
        if (Element letters = draw_letters(scene, row, caret_row); letters.valid()) body.child(std::move(letters));
    }
    draw_marks(scene, body, kInset);
    draw_fold_buttons(scene, body);
    draw_carets(scene, body);
    block.child(std::move(body));
    return block;
}

} // namespace guoi::editor
