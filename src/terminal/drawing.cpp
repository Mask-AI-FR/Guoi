#include "terminal/drawing.hpp"

#include "look/tokens.hpp"
#include "terminal/box_signs.hpp"
#include "terminal/colours.hpp"
#include "terminal/row_letters.hpp"

#include <bamboo/ime/ImeService.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

namespace guoi::terminal {

using bamboo::div;
using bamboo::Element;
using bamboo::px;

namespace {

using Rects = std::vector<bamboo::RectPaint>;

constexpr float kSmallestThumb = 28;
constexpr float kBesideThumb = 2; // as beside the bar of the code above it

char32_t sign_in(const Line& row, int cell) {
    return cell >= 0 && cell < static_cast<int>(row.cells.size()) ? row.cells[static_cast<std::size_t>(cell)] : U'\0';
}

int cells_of_sign(const Line& row, int cell) { return sign_in(row, cell + 1) == kSecondHalf ? 2 : 1; }

bamboo::Color colour_of_sign(char32_t sign, const Paint& paint) {
    if (sign >= 0xE0B0 && sign <= 0xE0B6) return paint.plate;
    return sign >= 0x2580 && sign <= 0x259F ? paint.exact : paint.letters;
}

// Collects what one frame needs, from the back to the front.
class Painter {
public:
    // At `covered` the caret draws the sign itself. Two on top of each other
    // would show a rim of the colour below.
    Painter(const Pane& pane, const Scene& scene, std::optional<Place> covered) : m_pane(pane), m_scene(scene), m_covered(covered) {}

    void add_rows() {
        for (std::size_t i = 0; i < m_scene.rows.size(); ++i) add_row(m_scene.first + static_cast<std::int64_t>(i), m_scene.rows[i]);
        add_selection();
    }

    void give_to(Element& surface) {
        surface.child(layer(std::move(m_behind)));
        for (Element& letters : m_letters) surface.child(std::move(letters));
        if (!m_signs.empty()) surface.child(layer(std::move(m_signs)));
    }

private:
    [[nodiscard]] Element layer(Rects rects) const {
        return div().absolute().left(0).top(0).w(px(m_pane.area.w)).h(px(m_pane.area.h)).ignore_pointer().paint_rects(std::move(rects));
    }

    // `from` and `to` are cells of a row.
    [[nodiscard]] bamboo::Rect box_of(std::int64_t row, int from, int to) const {
        const float x = m_pane.x_of(from);
        const float y = m_pane.y_of(row, m_scene.first);
        return {x, y, m_pane.x_of(to) - x, m_pane.y_of(row + 1, m_scene.first) - y};
    }

    struct RowInWork {
        std::int64_t number;
        const Line& row;
        RowLetters letters;
    };

    void add_row(std::int64_t number, const Line& row) {
        RowInWork work{number, row, {}};
        int cell = 0;
        for (const Line::Span& span : row.spans) {
            const Paint paint = paint_of(span.style);
            if (paint.behind) m_behind.push_back({box_of(number, cell, span.end), *paint.behind});
            if (!span.style.hidden) {
                for (int at = cell; at < span.end; ++at) add_sign(work, at, span.style, paint);
            }
            cell = span.end;
        }
        for (RowLetters::Piece& piece : work.letters.take(row)) m_letters.push_back(text_of_piece(m_pane, piece, m_pane.y_of(number, m_scene.first)));
    }

    void add_sign(RowInWork& to, int cell, const Style& style, const Paint& paint) {
        const char32_t sign = to.row.cells[static_cast<std::size_t>(cell)];
        if (sign == kSecondHalf || m_covered == Place{to.number, cell}) return;
        const float thin = std::max(std::round(m_pane.sizes.font / 12.5f / m_pane.sizes.pixel), 1.0f) * m_pane.sizes.pixel;
        const Pen pen{box_of(to.number, cell, cell + 1), m_pane.sizes.pixel, thin, colour_of_sign(sign, paint)};
        const bool drawn = sign > 0x2000 && draw_box_sign(sign, pen, m_signs);
        to.letters.add(drawn || sign == 0 ? U' ' : sign, cell, cells_of_sign(to.row, cell), {paint.letters, style});
    }

    void add_selection() {
        const Range& range = m_pane.selection.range();
        if (range.empty()) return;
        const std::int64_t end = m_scene.first + static_cast<std::int64_t>(m_scene.rows.size());
        const int columns = m_pane.size_that_fits().columns;
        for (std::int64_t row = std::max(range.from.row, m_scene.first); row <= range.to.row && row < end; ++row) {
            const int from = row == range.from.row ? range.from.cell : 0;
            // Where the text goes on in the next row, the colour does too.
            const int to = row == range.to.row ? range.to.cell : columns;
            m_behind.push_back({box_of(row, from, to), look::tokens().select});
        }
    }

    const Pane& m_pane;
    const Scene& m_scene;
    std::optional<Place> m_covered;
    Rects m_behind;
    Rects m_signs;
    std::vector<Element> m_letters;
};

const Line* row_of(const Scene& scene, std::int64_t number) {
    const std::int64_t place = number - scene.first;
    return place >= 0 && place < static_cast<std::int64_t>(scene.rows.size()) ? &scene.rows[static_cast<std::size_t>(place)] : nullptr;
}

// What the caret looks like now; nothing while it can not be seen.
std::optional<Caret::Shape> caret_now(const Pane& pane, const Scene& scene) {
    const Caret& caret = scene.caret;
    if (!row_of(scene, caret.row) || !caret.shown || !pane.running()) return std::nullopt;
    if (pane.has_focus && !pane.ui->caret_visible()) return std::nullopt;
    if (caret.shape != Caret::Shape::usual) return caret.shape;
    return scene.full_screen ? Caret::Shape::block : Caret::Shape::bar;
}

std::optional<Place> covered_by_caret(const Pane& pane, const Scene& scene) {
    if (!pane.has_focus || caret_now(pane, scene) != Caret::Shape::block) return std::nullopt;
    return Place{scene.caret.row, scene.caret.cell};
}

// The sign under a full block has to change its colour, or nobody can read it.
void draw_block_caret(const Pane& pane, const Scene& scene, const Line& row, Element& surface) {
    const float x = pane.x_of(scene.caret.cell);
    const float y = pane.y_of(scene.caret.row, scene.first);
    const float width = pane.x_of(scene.caret.cell + cells_of_sign(row, scene.caret.cell)) - x;
    Element block = div().absolute().left(x).top(y).w(px(width)).h(px(pane.sizes.row)).rounded(1).ignore_pointer();
    if (!pane.has_focus) return void(surface.child(block.border(1, look::tokens().faint)));
    surface.child(block.bg(look::tokens().here));
    const char32_t sign = sign_in(row, scene.caret.cell);
    if (sign == 0 || sign == U' ' || sign == kSecondHalf) return;
    RowLetters letters;
    letters.add(sign, scene.caret.cell, cells_of_sign(row, scene.caret.cell), {look::readable(look::tokens().slab, look::tokens().here), {}});
    for (RowLetters::Piece& piece : letters.take(row)) surface.child(text_of_piece(pane, piece, y));
}

void draw_caret(const Pane& pane, const Scene& scene, Element& surface) {
    const std::optional<Caret::Shape> shape = caret_now(pane, scene);
    if (!shape) return;
    const Caret& caret = scene.caret;
    if (shape == Caret::Shape::block) return draw_block_caret(pane, scene, *row_of(scene, caret.row), surface);
    const float x = pane.x_of(caret.cell);
    const float y = pane.y_of(caret.row, scene.first);
    Element line = div().absolute().ignore_pointer().bg(pane.has_focus ? look::tokens().here : look::tokens().stem);
    if (shape == Caret::Shape::under) surface.child(line.left(x).top(y + pane.sizes.row - 3).w(px(pane.sizes.cell)).h(px(2)));
    else surface.child(line.left(x - 1).top(y + 1).w(px(2)).h(px(pane.sizes.row - 3)));
}

// What an input method shows before a word is ready, for Chinese and others.
void draw_unfinished_word(const Pane& pane, const Scene& scene, Element& surface) {
    const auto* word = pane.ui->ime() ? pane.ui->ime()->preedit_for(pane.key) : nullptr;
    if (!word || word->empty() || !row_of(scene, scene.caret.row)) return;
    bamboo::TextRun run;
    run.text = word->text;
    run.color = look::tokens().text;
    run.underline = true;
    Element out = bamboo::text(word->text).absolute().left(pane.x_of(scene.caret.cell)).top(pane.y_of(scene.caret.row, scene.first));
    out.font_family(look::kCodeFont).text_size(pane.sizes.font).leading(pane.sizes.row / pane.sizes.font).text_wrap(bamboo::TextWrap::NoWrap);
    surface.child(out.text_runs({std::move(run)}).bg(look::tokens().raise).ignore_pointer());
}

void draw_link(const Pane& pane, const Scene& scene, Element& surface) {
    if (!pane.link.works()) return;
    const Range& range = pane.link.found->range;
    for (std::int64_t row = range.from.row; row <= range.to.row; ++row) {
        if (!row_of(scene, row)) continue;
        const float x = pane.x_of(row == range.from.row ? range.from.cell : 0);
        const float end = pane.x_of(row == range.to.row ? range.to.cell : pane.size_that_fits().columns);
        surface.child(div().absolute().left(x).top(pane.y_of(row, scene.first) + pane.sizes.row - 4).w(px(end - x)).h(px(1)).bg(look::tokens().text).ignore_pointer());
    }
}

} // namespace

Scene scene_of(Pane& pane) {
    Scene out;
    if (!pane.session) return out;
    const Session::Turn screen(*pane.session);
    pane.selection.check(*screen);
    out.first = pane.first_shown(*screen);
    out.oldest = screen->full_screen() ? screen->screen_row() : screen->first_row();
    out.end = screen->end_row();
    // One more than fits: a part of it can show at the bottom while the size changes.
    const std::int64_t last = std::min<std::int64_t>(out.end, out.first + pane.size_that_fits().rows + 1);
    for (std::int64_t row = out.first; row < last; ++row) out.rows.push_back(screen->row(row));
    out.caret = screen->caret();
    out.full_screen = screen->full_screen();
    if (pane.top && out.first + pane.size_that_fits().rows >= out.end) pane.top.reset(); // it follows new rows again
    return out;
}

bamboo::Rect thumb_of(const Pane& pane, std::int64_t oldest, std::int64_t end, std::int64_t first) {
    const auto all = static_cast<float>(end - oldest);
    const auto fits = static_cast<float>(pane.size_that_fits().rows);
    const float track = pane.area.h - 8;
    if (all <= fits || track <= kSmallestThumb) return {};
    const float height = std::max(track * fits / all, kSmallestThumb);
    const float place = std::clamp(static_cast<float>(first - oldest) / (all - fits), 0.0f, 1.0f);
    return {pane.area.w - look::kScrollBar - kBesideThumb, 4 + (track - height) * place, look::kScrollBar, height};
}

void draw_scene(const Pane& pane, const Scene& scene, Element& surface) {
    Painter painter(pane, scene, covered_by_caret(pane, scene));
    painter.add_rows();
    painter.give_to(surface);
    draw_link(pane, scene, surface);
    draw_caret(pane, scene, surface);
    draw_unfinished_word(pane, scene, surface);
    const bamboo::Rect thumb = thumb_of(pane, scene.oldest, scene.end, scene.first);
    if (thumb.w <= 0) return;
    const float strength = pane.pointer.drag == PointerState::Drag::bar ? 0.6f : 0.35f;
    surface.child(div().absolute().left(thumb.x).top(thumb.y).w(px(thumb.w)).h(px(thumb.h)).rounded(3).bg(bamboo::with_alpha(look::tokens().soft, strength)).ignore_pointer());
}

} // namespace guoi::terminal
