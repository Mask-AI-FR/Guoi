// Lists: their lines, the area they scroll in, and what is there without them.
#include "look/control.hpp"
#include "look/widgets.hpp"

#include "platform/tasks.hpp"
#include "text/columns.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <utility>

namespace guoi::look {

using bamboo::div;
using bamboo::px;

namespace {

constexpr float kPlaceLine = 18;
constexpr float kShortestPlace = 24;

// A row is one line, but the name of a file may hold a line break. The words
// keep their length, because the marks count bytes.
std::string in_one_line(std::string words) {
    std::ranges::replace(words, '\n', ' ');
    return words;
}

// The words with what was typed in the accent colour.
Element marked_words(const Row& row, Color colour) {
    const std::string words = in_one_line(row.words);
    Element out = label(words, colour);
    std::vector<bamboo::TextRun> runs;
    std::size_t done = 0;
    const auto add = [&](std::size_t end, Color paint) {
        if (end > done) runs.push_back({.text = text::all_seen(words.substr(done, end - done)), .color = paint});
        done = std::max(done, end);
    };
    for (const auto& [from, to] : row.marks) {
        if (from < done || to > words.size()) continue;
        add(from, colour);
        add(to, tokens().mark);
    }
    if (runs.empty()) return out;
    add(words.size(), colour);
    return out.text_runs(std::move(runs));
}

// The place gives way first, all of it: a hair less than it needs, and the name
// itself would end in dots. Where less than a short word of it would be left it
// goes altogether, because three dots alone say nothing: it falls below the
// first line, and only that line is seen.
Element words_of_place(const Row& row, Color colour) {
    Element out = div().flex_row().wrap().items_center().h(px(kPlaceLine)).clip().min_w(px(0)).shrink(1e6f);
    out.child(div().w(px(0)).h(px(kPlaceLine)).shrink(0));
    // "src" and "api" are shorter than that as a whole, and have to be seen too.
    const std::string place = text::all_seen(in_one_line(row.place));
    const float whole = std::floor(room_for(place, kSmallText).width);
    return out.child(label(place, colour, kSmallText).min_w(px(std::min(whole, kShortestPlace))));
}

// Lies over the row. As a border of the row itself it would move what others
// lay there: the arrow of a folder and the tick of a change hung lower than
// the words beside them.
Element keyboard_ring(float corners) {
    return div().absolute().left(0).top(0).right(0).bottom(0).rounded(corners).border(kFocusBorder, tokens().here).ignore_pointer();
}

// Counts such as "+14 −11" show what came in green and what went in red.
// A bare "+" (as in the shortcut "Ctrl +") stays quiet.
Element note_view(const std::string& text, Color weak) {
    const Tokens& t = tokens();
    Element out = label(text, weak, 11.5f).shrink(0);
    std::vector<bamboo::TextRun> runs;
    bool coloured = false;
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t space = text.find(' ', at);
        const std::size_t end = space == std::string::npos ? text.size() : space + 1;
        const std::string part = text.substr(at, end - at);
        const bool added = part.size() > 1 && part[0] == '+' && std::isdigit(static_cast<unsigned char>(part[1]));
        const bool removed = part.size() > 3 && part.starts_with("\u2212") && std::isdigit(static_cast<unsigned char>(part[3]));
        coloured = coloured || added || removed;
        runs.push_back({.text = text::all_seen(part), .color = added ? t.added_sign : removed ? t.removed_sign : weak});
        at = end;
    }
    return coloured ? Element(out.text_runs(std::move(runs))) : out;
}

// From left to right: the drawing, the words, their place and the note.
void add_parts(Element& out, const Row& row) {
    const Tokens& t = tokens();
    const Color at_rest = row.pale ? t.faint : row.strong ? t.text : t.soft;
    const Color words = row.chosen || row.raised ? t.text : at_rest;
    const Color weak = row.chosen || row.raised ? t.soft : t.faint; // faint is too weak on a raised surface
    const float drawn = row.pale && !row.chosen ? 0.7f : 1; // nobody has to read a drawing
    const Color of_icon = row.icon.starts_with("Folder") ? t.folder : row.chosen ? t.text : t.soft;
    if (!row.icon.empty()) out.child(icon(row.icon, 15, of_icon).shrink(0).opacity(drawn));
    if (!row.file.empty()) out.child(file_icon(row.file).shrink(0).opacity(drawn));
    out.child(marked_words(row, words));
    if (!row.place.empty()) out.child(words_of_place(row, weak));
    if (!row.note.empty()) out.child(bamboo::spacer()).child(note_view(row.note, weak));
}

void add_clicks(Ui& ui, Element& out, const Row& row) {
    if (row.click) out.on_click(row.click).press_keeps_focus().cursor(bamboo::Cursor::Hand);
    if (row.double_click) out.on_double_click(row.double_click);
    if (!row.menu) return;
    out.on_right_click([&ui, menu = row.menu](float, float) {
        const bamboo::PointerPosition at = ui.pointer_position();
        menu(at.x, at.y);
    });
}

} // namespace

Element row(Ui& ui, const Row& row) {
    const Tokens& t = tokens();
    const Color chosen = row.raised ? t.lift_pick : t.raise;
    const float corners = row.raised ? 6 : 7;
    Element out = div().flex_row().items_center().gap(row.strong ? 6 : 8).h(px(kRow)).shrink(0).rounded(corners);
    out.pl(row.indent).pr(kRowRoom).bg(row.chosen ? chosen : bamboo::with_alpha(chosen, 0));
    if (row.chosen && !row.raised) out.child(div().absolute().left(0).top(5).w(px(3)).h(px(16)).rounded(1.5f).bg(t.lead).ignore_pointer());
    if (row.keyboard) out.child(keyboard_ring(corners));
    add_parts(out, row);
    add_clicks(ui, out, row);
    if (!row.chosen && row.click) colour_when_hovered(out, bamboo::with_alpha(chosen, 0.55f));
    return out;
}

Element scroll_area(std::string_view key) {
    bamboo::ScrollOptions options;
    options.enabled = true;
    options.width = kScrollBar;
    options.hover_width = 8;
    // The bar lies over the rows: with a lane of its own the whole list would
    // jump to the side when the first row too many arrives.
    options.reserve_space = false;
    options.reveal = bamboo::ScrollbarReveal::OnContainerHover;
    return div().flex_col().grow().min_h(px(0)).min_w(px(0)).scroll_options(options).scroll_key(key);
}

// The area is wider than its place, and the rows end where they would without
// that. It has to be absolute: of everything else bamboui takes a press only
// inside the parent, and nobody could take hold of the bar.
// A list is no text, but bamboui shows the mouse icon for text over everything
// that has the keyboard and asks for no other one.
Element bar_beside(Element area, float room) {
    bamboo::Frame& frame = bamboo::detail::frame();
    for (const bamboo::NodeId row : frame.node(area.id()).children) frame.node(row).style.margin.right = room;
    area.style().scroll.inset = room - kScrollBar; // from the edge: it begins where the rows end
    area.absolute().left(0).top(0).right(-room).bottom(0);
    return div().flex_col().grow().min_h(px(0)).min_w(px(0)).cursor(bamboo::Cursor::Arrow).child(std::move(area));
}

Element empty_state(Ui&, std::string_view name, std::string_view words) {
    const Tokens& t = tokens();
    Element out = div().flex_col().grow().items_center().justify_center().gap(12).px(20).py(12);
    out.child(icon(name, 28, t.faint).shrink(0));
    Element sentence = label(words, t.soft).text_wrap(bamboo::TextWrap::Wrap).line_clamp(0).leading(1.45f);
    out.child(sentence.text_align(bamboo::TextAlign::Center).max_w(px(260)).shrink(0));
    return out;
}

Element empty_state(Ui& ui, std::string_view name, std::string_view words, const Button& extra) {
    return empty_state(ui, name, words).child(button(ui, extra).shrink(0));
}

namespace {

// Where the moving piece is now. One round in 1.4 s, by the clock: however
// often the window is drawn, it never jumps.
float part_of_round() {
    using namespace std::chrono;
    const auto now = duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    return static_cast<float>(now % 1400) / 1400.0f;
}

void draw_again_soon() {
    static bool asked = false;
    if (asked) return;
    asked = true;
    platform::after(0.05f, [] {
        asked = false;
        platform::repaint();
    });
}

} // namespace

Element progress_line(float part) {
    const Tokens& t = tokens();
    Element out = div().h(px(2)).full_width().shrink(0).rounded(1).bg(t.line).clip();
    if (part >= 0) return out.child(div().absolute().left(0).top(0).h(px(2)).w(bamboo::pct(std::min(part, 1.0f) * 100)).bg(t.here));
    // Only while it is on screen: the next build asks for the one after it.
    draw_again_soon();
    const float at = part_of_round();
    Element before = div().w(bamboo::pct(at * 75)).h(px(2)).shrink(0);
    return out.flex_row().child(std::move(before)).child(div().w(bamboo::pct(25)).h(px(2)).shrink(0).rounded(1).bg(t.here));
}

} // namespace guoi::look
