#include "window/side_bar.hpp"

#include "window/small_parts.hpp"

#include <array>
#include <string>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

struct Entry {
    SideView view;
    std::string_view icon;
    std::string_view tip;
    std::string_view command;
};
constexpr std::array<Entry, 4> kEntries = {{{SideView::files, "Folder", "Files", "view.files"},
                                            {SideView::search, "Search", "Search in all files", "view.search"},
                                            {SideView::changes, "BranchCompare", "Changes", "view.changes"},
                                            {SideView::problems, "AlertTriangle", "Problems", "view.problems"}}};

// Three digits do not fit on the button, and nobody counts that far.
std::string shown_count(int count) { return count > 99 ? "99+" : std::to_string(count); }

// `behind` hides the lines of the icon around the number, and only them: in
// another colour it cuts a piece out of the round corner of the chosen button.
Element badge(int count, bamboo::Color behind) {
    Element out = div().absolute().right(1).top(1).allow_overlap().flex_row().justify_center().ignore_pointer();
    out.min_w(px(14)).h(px(14)).px(3).rounded(7).bg(behind);
    out.child(look::label(shown_count(count), tokens().here, 10));
    return out;
}

Element view_button(Ui& ui, const SideBar& bar, const Entry& entry) {
    const bool chosen = entry.view == bar.view;
    Element out = div().flex_row().items_center().justify_center().w(px(36)).h(px(30)).rounded(8).shrink(0);
    if (chosen) out.bg(tokens().raise);
    out.child(look::icon(entry.icon, 17, chosen ? tokens().text : tokens().faint));
    const int count = entry.view == SideView::changes ? bar.changes : entry.view == SideView::problems ? bar.problems : 0;
    if (count > 0) out.child(badge(count, chosen ? tokens().raise : tokens().frame));
    out.on_click([choose = bar.choose, view = entry.view] { choose(view); }).cursor(bamboo::Cursor::Hand);
    hover_colour(out, tokens().raise);
    look::tip(ui, out, bar.keys.tip(entry.tip, entry.command));
    return out;
}

} // namespace

Element side_bar(Ui& ui, const SideBar& bar) {
    Element buttons = div().flex_row().gap(4).px(8).shrink(0);
    for (const Entry& entry : kEntries) buttons.child(view_button(ui, bar, entry));
    Element out = div().flex_col().w(px(bar.width)).shrink(0).min_h(px(0)).pt(2).gap(10);
    out.child(std::move(buttons));
    out.child(div().flex_col().grow().min_h(px(0)).px(8).pb(8).child(bar.build()));
    return out;
}

} // namespace guoi::window
