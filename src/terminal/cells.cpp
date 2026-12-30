#include "terminal/cells.hpp"

#include <algorithm>
#include <cstdint>

namespace guoi::terminal {

namespace {

constexpr std::uint32_t kSecondHalfThere = 0xFFFFFFFF; // libvterm's mark behind a wide sign

Colour from_engine(const VTermColor& colour, bool usual) {
    if (usual) return {};
    if (VTERM_COLOR_IS_INDEXED(&colour)) return {Colour::Kind::numbered, colour.indexed.idx, 0, 0};
    return {Colour::Kind::exact, colour.rgb.red, colour.rgb.green, colour.rgb.blue};
}

VTermColor to_engine(const Colour& colour, const VTermColor& usual) {
    VTermColor out = usual;
    if (colour.kind == Colour::Kind::numbered) vterm_color_indexed(&out, colour.red);
    if (colour.kind == Colour::Kind::exact) vterm_color_rgb(&out, colour.red, colour.green, colour.blue);
    return out;
}

Style from_engine(const VTermScreenCell& cell) {
    Style out;
    out.letters = from_engine(cell.fg, VTERM_COLOR_IS_DEFAULT_FG(&cell.fg));
    out.behind = from_engine(cell.bg, VTERM_COLOR_IS_DEFAULT_BG(&cell.bg));
    out.bold = cell.attrs.bold;
    out.italic = cell.attrs.italic;
    out.underlined = cell.attrs.underline != VTERM_UNDERLINE_OFF;
    out.crossed_out = cell.attrs.strike;
    out.swapped = cell.attrs.reverse;
    out.hidden = cell.attrs.conceal;
    out.weak = cell.attrs.dim;
    return out;
}

VTermScreenCell to_engine(const Style& style, const UsualColours& usual) {
    VTermScreenCell out{};
    out.width = 1;
    out.fg = to_engine(style.letters, usual.letters);
    out.bg = to_engine(style.behind, usual.behind);
    out.attrs.bold = style.bold;
    out.attrs.italic = style.italic;
    out.attrs.underline = style.underlined ? VTERM_UNDERLINE_SINGLE : VTERM_UNDERLINE_OFF;
    out.attrs.strike = style.crossed_out;
    out.attrs.reverse = style.swapped;
    out.attrs.conceal = style.hidden;
    out.attrs.dim = style.weak;
    return out;
}

} // namespace

void add_cell(Line& line, const VTermScreenCell& cell) {
    if (cell.chars[0] == kSecondHalfThere) {
        // libvterm gives this half no colours of its own.
        return add_cell(line, kSecondHalf, line.spans.empty() ? Style{} : line.spans.back().style);
    }
    // Codes between 0x7F and 0x9F mean nothing here, and fonts have a box for them.
    const char32_t sign = cell.chars[0] >= 0x7F && cell.chars[0] < 0xA0 ? U'\0' : static_cast<char32_t>(cell.chars[0]);
    add_cell(line, sign, from_engine(cell));
    std::u32string marks;
    for (int i = 1; i < VTERM_MAX_CHARS_PER_CELL && cell.chars[i - 1] != 0 && cell.chars[i] != 0; ++i) marks.push_back(cell.chars[i]);
    if (!marks.empty()) line.marks.emplace_back(static_cast<int>(line.cells.size()) - 1, std::move(marks));
}

bool is_empty(const VTermScreenCell& cell) {
    return cell.chars[0] == 0 && VTERM_COLOR_IS_DEFAULT_BG(&cell.bg) && !cell.attrs.reverse && !cell.attrs.underline && !cell.attrs.strike;
}

void to_cells(const Line& line, const UsualColours& usual, int columns, VTermScreenCell* cells) {
    const int size = std::min(static_cast<int>(line.cells.size()), columns);
    std::fill(cells, cells + columns, to_engine(Style{}, usual));
    int cell = 0;
    for (const Line::Span& span : line.spans) {
        const VTermScreenCell plain = to_engine(span.style, usual);
        for (; cell < std::min(span.end, size); ++cell) {
            cells[cell] = plain;
            const char32_t sign = line.cells[static_cast<std::size_t>(cell)];
            cells[cell].chars[0] = sign == kSecondHalf ? 0 : sign;
            if (sign == kSecondHalf && cell > 0) cells[cell - 1].width = 2;
        }
    }
    for (const auto& [place, signs] : line.marks) {
        if (place >= size) break;
        for (std::size_t i = 0; i < signs.size() && i + 1 < VTERM_MAX_CHARS_PER_CELL; ++i) cells[place].chars[i + 1] = signs[i];
    }
}

} // namespace guoi::terminal
