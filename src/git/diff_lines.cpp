#include "git/diff_lines.hpp"

#include "git/diff_code.hpp"
#include "git/plain_words.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

namespace guoi::git {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kSign = 26;
constexpr float kBetween = 1;  // the line between two columns
constexpr int kSpareRows = 24; // built above and below what is seen

struct Sizes {
    float cell = 0;
    float row = 0;
    float lift = 0;   // from the top of a row down to its letters
    float before = 0; // the column with the old numbers
    float now = 0;    // and with the new ones
    float code = 0;   // where the code starts, in the first column
    float column = 0; // how wide that is: all, or the left half
    float beyond = 0; // how much of the longest line does not fit
};

int digits(std::size_t number) { return static_cast<int>(std::to_string(number).size()); }

Sizes sizes_of(const DiffLines& lines) {
    constexpr float kRight = 24; // so the longest line does not end at the edge
    Sizes out;
    const auto letter = bamboo::txt::api::measure("M", lines.font_size, 0, look::kCodeFont, bamboo::FontWeight::Regular);
    out.cell = letter.width;
    out.row = diff_row_height(lines.font_size);
    out.lift = std::floor((out.row - letter.height) / 2);
    const float number = static_cast<float>(digits(std::max(lines.comparison.before.size(), lines.comparison.now.size()))) * out.cell + 8;
    out.before = std::max(28.0f, number);
    out.now = std::max(26.0f, number);
    out.code = lines.side_by_side ? out.before + kSign : out.before + out.now + kSign;
    out.column = lines.side_by_side ? std::floor((lines.width - kBetween) / 2) : lines.width;
    out.beyond = std::max(0.0f, static_cast<float>(lines.comparison.widest) * out.cell + kRight - (out.column - out.code));
    return out;
}

std::string sideways_key(const DiffLines& lines) { return lines.key + "/sideways"; }

void tint(Element& row, RowKind kind) {
    if (kind == RowKind::added) row.bg(tokens().added);
    if (kind == RowKind::removed) row.bg(tokens().removed);
}

// The line to open for a row. A removed line is gone, so the one after it.
int line_to_open(const std::vector<Row>& rows, std::size_t at) {
    for (std::size_t i = at; i < rows.size(); ++i) {
        if (rows[i].now >= 0) return rows[i].now;
    }
    for (std::size_t i = at; i-- > 0;) {
        if (rows[i].now >= 0) return rows[i].now;
    }
    return 0;
}

// Draws one row after the other; what they have in common is worked out once.
class Drawing {
public:
    Drawing(Ui& ui, const DiffLines& lines, const Sizes& sizes)
        : m_lines(lines), m_sizes(sizes),
          m_box{.comparison = lines.comparison, .colours = lines.colours, .font_size = lines.font_size, .cell = sizes.cell, .row = sizes.row, .lift = sizes.lift,
                .left = std::min(ui.scroll_offset_x(sideways_key(lines)), sizes.beyond)} {}

    [[nodiscard]] Element row(std::size_t at) const {
        if (m_lines.rows[at].kind == RowKind::gap) return gap(at);
        Element out = m_lines.side_by_side ? two_halves(at) : one_line(at);
        if (m_lines.go_to) out.on_double_click(go_to(at));
        return out;
    }

private:
    [[nodiscard]] Element line() const { return div().flex_row().items_center().shrink(0).h(px(m_sizes.row)); }
    [[nodiscard]] std::function<void()> go_to(std::size_t at) const {
        return [go_to = m_lines.go_to, line = line_to_open(m_lines.rows, at)] { go_to(line); };
    }

    // One short word in a column of its own.
    [[nodiscard]] Element word(std::string_view words, bamboo::Color colour, float width, bamboo::TextAlign align) const {
        return look::label(words, colour, m_lines.font_size).font_family(look::kCodeFont).text_align(align).shrink(0).w(px(width)).h(px(m_sizes.row)).pt(m_sizes.lift);
    }

    // A click on it goes to that line of the file.
    [[nodiscard]] Element number(int line, float width, std::size_t at) const {
        Element out = word(line >= 0 ? std::to_string(line + 1) : std::string(), tokens().faint, width, bamboo::TextAlign::End);
        if (m_lines.go_to) out.on_click(go_to(at)).cursor(bamboo::Cursor::Hand);
        return out;
    }

    [[nodiscard]] Element sign(RowKind kind) const {
        if (kind == RowKind::added) return word("+", tokens().added_sign, kSign, bamboo::TextAlign::Center);
        if (kind == RowKind::removed) return word("\u2212", tokens().removed_sign, kSign, bamboo::TextAlign::Center);
        return div().w(px(kSign)).shrink(0);
    }

    [[nodiscard]] Element one_line(std::size_t at) const {
        const Row& row = m_lines.rows[at];
        const bool old = row.kind == RowKind::removed;
        Element out = line().full_width();
        tint(out, row.kind);
        out.child(number(row.before, m_sizes.before, at)).child(number(row.now, m_sizes.now, at)).child(sign(row.kind));
        return out.child(code_of(m_box, old ? Side::before : Side::now, old ? row.before : row.now, row.kind != RowKind::same));
    }

    [[nodiscard]] Element half(std::size_t at, Side side) const {
        const Row& row = m_lines.rows[at];
        const bool old = side == Side::before;
        const int shown = old ? row.before : row.now;
        Element out = line().w(px(old ? m_sizes.column : m_lines.width - m_sizes.column - kBetween));
        if (shown < 0) return out.bg(tokens().band); // the other side has a line here, this one has not
        const RowKind kind = row.kind == RowKind::same ? RowKind::same : old ? RowKind::removed : RowKind::added;
        tint(out, kind);
        return out.child(number(shown, m_sizes.before, at)).child(sign(kind)).child(code_of(m_box, side, shown, kind != RowKind::same));
    }

    [[nodiscard]] Element two_halves(std::size_t at) const { return line().full_width().gap(kBetween).child(half(at, Side::before)).child(half(at, Side::now)); }

    [[nodiscard]] Element gap(std::size_t at) const {
        const Row& row = m_lines.rows[at];
        Element out = line().full_width().bg(tokens().band);
        out.child(div().w(px(m_sizes.code - kSign)).shrink(0));
        out.child(div().flex_row().justify_center().shrink(0).w(px(kSign)).child(look::icon("ChevronDown", 11, tokens().faint)));
        out.child(look::label(count(row.hidden, "line", "lines"), tokens().faint, look::kSmallText));
        out.on_click([open = m_lines.open_gap, row] { open(row); }).cursor(bamboo::Cursor::Hand);
        bamboo::Style hovered = out.style();
        hovered.bg = tokens().raise;
        out.hover_style(hovered);
        return out;
    }

    const DiffLines& m_lines;
    const Sizes& m_sizes;
    CodeBox m_box;
};

bamboo::ScrollOptions thin_bar(bamboo::ScrollAxis axis) {
    bamboo::ScrollOptions out;
    out.enabled = true;
    out.axis = axis;
    out.width = 6; // the same as in every list
    out.hover_width = 8;
    out.reserve_space = false;
    out.reveal = bamboo::ScrollbarReveal::OnContainerHover;
    return out;
}

// Long lines move under a bar of their own, so that the numbers stay in sight.
// It is an area as wide as they are, with nothing in it.
Element sideways_bar(const DiffLines& lines, const Sizes& sizes) {
    constexpr float kHeight = 12;
    Element out = div().flex_col().absolute().left(sizes.code).right(0).bottom(0).h(px(kHeight));
    bamboo::ScrollOptions options = thin_bar(bamboo::ScrollAxis::Horizontal);
    options.reveal = bamboo::ScrollbarReveal::Visible; // says that there is more to see
    out.scroll_options(options).scroll_key(sideways_key(lines));
    out.child(div().w(px(lines.width - sizes.code + sizes.beyond)).h(px(1)).shrink(0));
    out.on_scroll([](float, float, float, float) { platform::repaint(); });
    return out;
}

Element space(float height) { return div().h(px(height)).shrink(0); }

} // namespace

float diff_row_height(float font_size) { return std::round(font_size * 1.68f); }

bool move_sideways(Ui& ui, const DiffLines& lines, float by) {
    const float beyond = sizes_of(lines).beyond;
    if (beyond <= 0) return false;
    const std::string key = sideways_key(lines);
    ui.set_scroll_offset_x(key, std::clamp(ui.scroll_offset_x(key) + by, 0.0f, beyond));
    platform::repaint();
    return true;
}

Element diff_lines(Ui& ui, const DiffLines& lines) {
    const Sizes sizes = sizes_of(lines);
    const float row = sizes.row;
    const int all = static_cast<int>(lines.rows.size());
    // Where this was scrolled to can be behind the end now: there was more to show.
    const float lowest = std::max(0.0f, kDiffTop + static_cast<float>(all) * row + kDiffBottom - lines.height);
    const int top = static_cast<int>((std::min(ui.scroll_offset(lines.key), lowest) - kDiffTop) / row);
    const int first = std::clamp(top - kSpareRows, 0, all);
    const int last = std::clamp(top + static_cast<int>(lines.height / row) + 2 + kSpareRows, first, all);

    // No height in percent, for the same reason as in DiffView::build().
    Element scrolled = div().flex_col().grow().min_h(px(0)).scroll_options(thin_bar(bamboo::ScrollAxis::Vertical)).scroll_key(lines.key);
    scrolled.virtualized().virtual_row_height(row).virtual_overscan_rows(static_cast<float>(kSpareRows));
    scrolled.child(space(kDiffTop + static_cast<float>(first) * row));
    const Drawing drawing(ui, lines, sizes);
    const int current_end = end_of_change(lines.rows, lines.current);
    for (int i = first; i < last; ++i) {
        Element shown = drawing.row(static_cast<std::size_t>(i));
        // Shows where the keyboard is.
        if (i >= lines.current && i <= current_end) shown.child(div().absolute().left(0).top(0).w(px(3)).h(px(row)).bg(tokens().here));
        scrolled.child(std::move(shown));
    }
    scrolled.child(space(static_cast<float>(all - last) * row + kDiffBottom));

    Element out = div().flex_col().grow().min_h(px(0)).child(std::move(scrolled));
    if (lines.side_by_side) out.child(div().absolute().left(sizes.column).top(0).bottom(0).w(px(kBetween)).bg(tokens().line));
    if (sizes.beyond > 0) out.child(sideways_bar(lines, sizes));
    return out;
}

} // namespace guoi::git
