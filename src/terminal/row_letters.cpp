#include "terminal/row_letters.hpp"

#include "look/tokens.hpp"
#include "terminal/pane.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <utility>

namespace guoi::terminal {

namespace {

constexpr char32_t kAsPicture = 0xFE0F; // asks for the coloured, wide form of the sign before it

bool same_look(const RowLetters::Look& a, const RowLetters::Look& b) {
    return a.colour.r == b.colour.r && a.colour.g == b.colour.g && a.colour.b == b.colour.b && a.style.italic == b.style.italic &&
           a.style.underlined == b.style.underlined && a.style.crossed_out == b.style.crossed_out;
}

// How many cells the drawing of text gives a sign. It knows more signs than
// the terminal does, or fewer.
int cells_when_drawn(char32_t sign, const std::u32string* marks) {
    if ((sign < 0x7F && !marks) || text::is_control(sign)) return 1;
    const int cells = bamboo::txt::api::cell_columns(sign);
    return cells == 1 && marks && marks->find(kAsPicture) != std::u32string::npos ? 2 : cells;
}

bamboo::TextRun run_of(const RowLetters::Look& look) {
    bamboo::TextRun out;
    out.color = look.colour;
    out.italic = look.style.italic;
    out.underline = look.style.underlined;
    out.strikethrough = look.style.crossed_out;
    return out;
}

using Marks = std::vector<std::pair<int, std::u32string>>;

// The accents on the sign in this cell. Asked from left to right, so `next`
// only moves on.
const std::u32string* marks_in(int cell, const Marks& all, std::size_t& next) {
    while (next < all.size() && all[next].first < cell) ++next;
    return next < all.size() && all[next].first == cell ? &all[next].second : nullptr;
}

// What one sees is all there is: a sign without a shape could hide something, or
// turn the rest of the row around. With a cell of its own it has a picture there.
// Without one it is left out, because programs count on it to take no room.
std::string for_the_eye(char32_t sign, const std::u32string* marks) {
    std::string out;
    if (text::is_control(sign)) out = text::picture_of(sign);
    else append_sign(out, sign);
    if (!marks) return out;
    for (const char32_t mark : *marks) {
        if (!text::is_control(mark)) append_sign(out, mark);
    }
    return out;
}

// A space shows nothing, unless something is drawn below or through it.
bool can_be_seen(char32_t sign, const Style& style) { return sign != U' ' || style.underlined || style.crossed_out; }

} // namespace

void RowLetters::add(char32_t sign, int cell, int cells, const Look& look) {
    if (m_looks.empty() || !same_look(m_looks.back(), look)) m_looks.push_back(look);
    m_signs.push_back({sign, cell, cells, m_looks.size() - 1});
}

std::vector<RowLetters::Piece> RowLetters::take(const Line& row) {
    std::vector<Piece> out;
    int next = -1; // the cell where the last piece goes on
    std::size_t look = 0;
    std::size_t next_mark = 0;
    for (const Sign& sign : m_signs) {
        const std::u32string* own = marks_in(sign.cell, row.marks, next_mark);
        if (next != sign.cell && !can_be_seen(sign.sign, m_looks[sign.look].style)) continue; // before the first letter
        if (next != sign.cell) out.push_back({sign.cell, {}, {}});
        Piece& piece = out.back();
        if (piece.runs.empty() || look != sign.look) piece.runs.push_back(run_of(m_looks[sign.look]));
        look = sign.look;
        const std::string shown = for_the_eye(sign.sign, own);
        piece.text += shown;
        piece.runs.back().text += shown;
        next = cells_when_drawn(sign.sign, own) == sign.cells ? sign.cell + sign.cells : -1;
    }
    return out;
}

bamboo::Element text_of_piece(const Pane& pane, RowLetters::Piece& piece, float top) {
    const Sizes& sizes = pane.sizes;
    bamboo::Element out = bamboo::text(piece.text).absolute();
    out.left(kSpaceLeft + static_cast<float>(piece.cell) * sizes.cell).top(top + sizes.lift).ignore_pointer();
    out.font_family(look::kCodeFont).text_size(sizes.font).leading(sizes.row / sizes.font).cell_grid(sizes.cell);
    return out.text_wrap(bamboo::TextWrap::NoWrap).text_selectable(false).text_color(look::tokens().soft).text_runs(std::move(piece.runs));
}

} // namespace guoi::terminal
