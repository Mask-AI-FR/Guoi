#include "git/diff_code.hpp"

#include "git/code_line.hpp"
#include "look/widgets.hpp"

#include <utility>

namespace guoi::git {

namespace {

using bamboo::Element;
using bamboo::div;
using bamboo::px;
using look::tokens;

template <class Marks>
const std::vector<Piece>* marks_at(const Marks& marks, int line) {
    const auto found = marks.find(line);
    return found == marks.end() ? nullptr : &found->second;
}

// Everything stands at its own place in the row: a box around it would be one
// more thing to draw, for each of a hundred lines.
Element placed(const CodeBox& box, Element element, int cell) {
    return element.absolute().left(static_cast<float>(cell) * box.cell - box.left).top(box.lift);
}

Element mark(const CodeBox& box, const Cells& cells, Side side) {
    constexpr float kGap = 2; // to the row's edges
    Element out = placed(box, div(), cells.from).top(kGap);
    out.w(px(static_cast<float>(cells.to - cells.from) * box.cell)).h(px(box.row - 2 * kGap)).rounded(3);
    return out.bg(side == Side::now ? tokens().added_word : tokens().removed_word);
}

Element letters(const CodeBox& box, CodeText shown) {
    Element out = bamboo::text(shown.text).text_runs(std::move(shown.runs)).text_color(tokens().text).font_family(look::kCodeFont);
    return placed(box, out.text_size(box.font_size).cell_grid(box.cell).text_wrap(bamboo::TextWrap::NoWrap), 0);
}

} // namespace

Element code_of(const CodeBox& box, Side side, int line, bool changed) {
    static const std::vector<syntax::Span> none;
    const bool old = side == Side::before;
    const Comparison& all = box.comparison;
    const std::vector<std::string_view>& texts = old ? all.before : all.now;
    const auto at = static_cast<std::size_t>(line);
    Element out = div().grow().min_w(px(0)).h(px(box.row)).clip().cursor(bamboo::Cursor::IBeam);
    if (at >= texts.size()) return out;

    const std::string_view shown = shown_line(texts[at]);
    const std::vector<Piece>* marks = old ? marks_at(all.marks.before, line) : marks_at(all.marks.now, line);
    if (changed && marks) {
        for (const Piece& piece : *marks) out.child(mark(box, cells_of(shown, piece), side));
    }
    const std::vector<std::vector<syntax::Span>>* colours = !box.colours ? nullptr : old ? &box.colours->before : &box.colours->now;
    CodeText words = code_text(shown, colours && at < colours->size() ? (*colours)[at] : none);
    if (!words.text.empty()) out.child(letters(box, std::move(words)));
    if (changed && !has_break(texts[at])) {
        const int end = cells_of(shown, {0, static_cast<int>(shown.size())}).to;
        out.child(placed(box, look::label("no line break at the end", tokens().faint, look::kSmallText), end + 2));
    }
    return out;
}

} // namespace guoi::git
