#include "terminal/row_letters.hpp"

#include "look/tokens.hpp"
#include "terminal/pane.hpp"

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
    if (sign < 0x7F && !marks) return 1;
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

} // namespace

void RowLetters::add(char32_t sign, int cell, int cells, const Look& look) {
    if (m_looks.empty() || !same_look(m_looks.back(), look)) m_looks.push_back(look);
    m_signs.push_back({sign, cell, cells, m_looks.size() - 1});
}

std::vector<RowLetters::Piece> RowLetters::take(const Line& row) {
    std::vector<Piece> out;
    int next = -1; // the cell where the last piece goes on
    std::size_t look = 0;
    auto marks = row.marks.begin();
    for (const Sign& sign : m_signs) {
        while (marks != row.marks.end() && marks->first < sign.cell) ++marks;
        const std::u32string* own = marks != row.marks.end() && marks->first == sign.cell ? &marks->second : nullptr;
        const bool plain = !m_looks[sign.look].style.underlined && !m_looks[sign.look].style.crossed_out;
        if (sign.sign == U' ' && next != sign.cell && plain) continue; // nothing to see before the first letter
        if (next != sign.cell) out.push_back({sign.cell, {}, {}});
        Piece& piece = out.back();
        if (piece.runs.empty() || look != sign.look) piece.runs.push_back(run_of(m_looks[sign.look]));
        look = sign.look;
        std::string text;
        append_sign(text, sign.sign);
        if (own) {
            for (const char32_t mark : *own) append_sign(text, mark);
        }
        piece.text += text;
        piece.runs.back().text += text;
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
