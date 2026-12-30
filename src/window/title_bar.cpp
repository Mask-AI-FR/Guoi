#include "window/title_bar.hpp"

#include "look/widgets.hpp"
#include "window/small_parts.hpp"

#include <bamboo/core/window_extras.hpp>

#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr float kControl = 29;
constexpr float kMenuTop = look::kTitleBar - 5;

Element folder_button(const TitleBar& bar) {
    Element out = div().flex_row().items_center().gap(9).h(px(34)).pl(6).pr(8).rounded(8).min_w(px(0)).ignore_drag();
    out.child(look::logo(24));
    out.child(look::label(bar.folder.empty() ? "Guoi" : bar.folder, tokens().text, 13.5f).min_w(px(0)));
    out.child(look::icon("ChevronDown", 13, tokens().faint));
    out.on_click([open = bar.folder_menu] { open(8, kMenuTop); }).cursor(bamboo::Cursor::Hand);
    hover_colour(out, tokens().raise);
    return div().flex_row().items_center().pl(6).pr(6).w(px(bar.room.name)).shrink(0).child(std::move(out));
}

Element search_box(Ui& ui, const TitleBar& bar) {
    if (bar.room.search <= 0) return look::icon_button(ui, "Search", "Find a file, some text, a command", bar.find).ignore_drag();
    Element out = div().flex_row().items_center().gap(8).h(px(kControl)).pl(9).pr(7).rounded(8).ignore_drag();
    out.w(px(bar.room.search)).shrink(0).bg(tokens().slab).border(1, tokens().line);
    out.child(look::icon("Search", 14, tokens().faint));
    const bool words = bar.room.search_words;
    out.child(look::label(words ? "Find a file, some text, a command" : "Find", tokens().faint, 12.5f).grow().min_w(px(0)));
    if (bar.room.search_shortcut && !bar.find_keys.empty()) out.child(look::key_cap(bar.find_keys));
    out.on_click(bar.find).cursor(bamboo::Cursor::Hand);
    bamboo::Style hovered = out.style();
    hovered.border_color = tokens().edge;
    out.hover_style(hovered);
    return out;
}

// Run and the small arrow beside it are one piece: the arrow chooses what runs.
Element run_button(Ui& ui, const TitleBar& bar) {
    const float right = ui.width() - 106;
    Element start = div().flex_row().items_center().gap(6).h(px(kControl)).pl(9).pr(bar.room.run_word ? 8 : 6).rounded(8);
    start.child(look::icon(bar.running ? "RecordStop" : "Play", 14, tokens().text));
    if (bar.room.run_word) start.child(look::label(bar.running ? "Stop" : "Run", tokens().text));
    start.on_click(bar.run).cursor(bamboo::Cursor::Hand);
    hover_colour(start, tokens().pick);
    look::tip(ui, start, bar.run_tip);

    Element choose = div().flex_row().items_center().justify_center().w(px(22)).h(px(kControl)).rounded(8);
    choose.child(look::icon("ChevronDown", 12, tokens().soft));
    choose.on_click([open = bar.run_menu, right] { open(right - 240, kMenuTop); }).cursor(bamboo::Cursor::Hand);
    hover_colour(choose, tokens().pick);
    look::tip(ui, choose, bar.choose_tip);

    Element out = div().flex_row().shrink(0).rounded(8).bg(tokens().raise).ignore_drag();
    return out.child(std::move(start)).child(std::move(choose));
}

Element window_button(Ui& ui, std::string_view icon, float size, std::string_view words) {
    Element out = div().flex_row().items_center().justify_center().w(px(28)).h(px(28)).rounded(7).ignore_drag();
    out.child(look::icon(icon, size, tokens().soft));
    hover_colour(out, tokens().raise);
    look::tip(ui, out, std::string(words));
    return out;
}

// The same button leads out of full screen, for whoever came there by F11 and
// looks for the way back.
void fill_or_go_back(Ui& ui) {
    if (bamboo::is_fullscreen(ui)) bamboo::toggle_fullscreen(ui);
    else ui.window_maximize();
}

Element window_buttons(Ui& ui) {
    const bool big = ui.window_is_maximized() || bamboo::is_fullscreen(ui);
    Element out = div().flex_row().items_center().gap(2).shrink(0);
    out.child(window_button(ui, "Subtract", 15, "Minimise").on_click([&ui] { ui.window_minimize(); }));
    out.child(window_button(ui, big ? "ChromeRestore" : "Square", 13, big ? "Back to normal size" : "Fill the screen")
                  .on_click([&ui] { fill_or_go_back(ui); }));
    out.child(window_button(ui, "Cancel", 15, "Close").on_click([&ui] { ui.window_close(); }));
    return out;
}

} // namespace

Element title_bar(Ui& ui, const TitleBar& bar) {
    Element out = div().flex_row().items_center().h(px(look::kTitleBar)).shrink(0).pr(8);
    out.drag_item("window").on_drag_start([&ui] { ui.window_start_drag(); });
    out.key("title-bar").on_double_click([&ui] { fill_or_go_back(ui); });
    out.child(folder_button(bar));
    out.child(search_box(ui, bar));
    out.child(bamboo::spacer());
    if (bar.can_run) out.child(run_button(ui, bar).mx(10));
    out.child(window_buttons(ui));
    return out;
}

} // namespace guoi::window
