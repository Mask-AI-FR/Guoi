#include "window/title_bar.hpp"

#include "look/widgets.hpp"
#include "window/small_parts.hpp"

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
constexpr float kWindowButton = 28;
constexpr float kWindowGap = 2;
constexpr float kRightEdge = 8;
constexpr float kBesideRun = 10;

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
    out.child(look::label(bar.room.search_words, tokens().faint, 12.5f).grow().min_w(px(0)));
    if (bar.room.search_shortcut && !bar.find_keys.empty()) out.child(look::key_cap(bar.find_keys));
    out.on_click(bar.find).cursor(bamboo::Cursor::Hand);
    bamboo::Style hovered = out.style();
    hovered.border_color = tokens().edge;
    out.hover_style(hovered);
    return out;
}

Element update_button(Ui& ui, const TitleBar& bar) {
    const UpdateButton& what = *bar.update;
    const bamboo::Color behind = what.accent ? tokens().solid : tokens().raise;
    const bamboo::Color words = what.accent ? tokens().on_solid : tokens().soft;
    const bamboo::Color icon_colour = what.accent ? tokens().on_solid : tokens().mark;
    Element out = div().flex_row().items_center().gap(6).h(px(kControl)).px(bar.room.update_word ? 10 : 8).rounded(8).shrink(0).bg(behind).ignore_drag();
    out.child(look::icon(what.icon, 14, icon_colour));
    if (bar.room.update_word && !what.words.empty()) out.child(look::label(what.words, words, look::kSmallText));
    if (what.click) {
        out.on_click(what.click).cursor(bamboo::Cursor::Hand);
        hover_colour(out, what.accent ? bamboo::mix(tokens().solid, bamboo::colors::black, 0.14f) : tokens().pick);
    }
    look::tip(ui, out, what.tip);
    return out;
}

// Run and the small arrow beside it are one piece: the arrow chooses what runs.
Element run_button(Ui& ui, const TitleBar& bar) {
    Element start = div().flex_row().items_center().gap(6).h(px(kControl)).pl(9).pr(bar.room.run_word ? 8 : 6).rounded(8);
    start.child(look::icon(bar.running ? "RecordStop" : "Play", 14, bar.running ? tokens().removed_sign : tokens().added_sign));
    if (bar.room.run_word) start.child(look::label(bar.running ? "Stop" : "Run", tokens().text));
    start.on_click(bar.run).cursor(bamboo::Cursor::Hand);
    hover_colour(start, tokens().pick);
    look::tip(ui, start, bar.run_tip);

    Element choose = div().flex_row().items_center().justify_center().w(px(22)).h(px(kControl)).rounded(8);
    choose.child(look::icon("ChevronDown", 12, tokens().soft));
    choose.on_click(bar.run_menu).cursor(bamboo::Cursor::Hand);
    hover_colour(choose, tokens().pick);
    look::tip(ui, choose, bar.choose_tip);

    Element out = div().flex_row().shrink(0).rounded(8).bg(tokens().raise).ignore_drag();
    return out.child(std::move(start)).child(std::move(choose));
}

Element window_button(Ui& ui, std::string_view icon, float size, std::string_view words) {
    Element out = div().flex_row().items_center().justify_center().w(px(kWindowButton)).h(px(kWindowButton)).rounded(7).ignore_drag();
    out.child(look::icon(icon, size, tokens().soft));
    hover_colour(out, tokens().raise);
    look::tip(ui, out, std::string(words));
    return out;
}

// The same button leads out of full screen, for whoever came there by F11 and
// looks for the way back. And it leads there where the desktop knows no other
// way to make a window big.
void fill_or_go_back(Ui& ui, bamboo::WindowAbilities desktop) {
    if (bamboo::is_fullscreen(ui) || !desktop.maximize) bamboo::toggle_fullscreen(ui);
    else ui.window_maximize();
}

Element window_buttons(Ui& ui, bamboo::WindowAbilities desktop) {
    const bool big = fills_the_screen(ui);
    Element out = div().flex_row().items_center().gap(kWindowGap).shrink(0);
    // Some desktops have no place where a window could go: no button that does nothing.
    if (desktop.minimize) out.child(window_button(ui, "Subtract", 15, "Minimise").on_click([&ui] { ui.window_minimize(); }));
    out.child(window_button(ui, big ? "ChromeRestore" : "Square", 13, big ? "Back to normal size" : "Fill the screen")
                  .on_click([&ui, desktop] { fill_or_go_back(ui, desktop); }));
    out.child(window_button(ui, "Cancel", 15, "Close").on_click([&ui] { ui.window_close(); }));
    return out;
}

} // namespace

float run_button_end(const Ui& ui, bamboo::WindowAbilities desktop) {
    const float buttons = desktop.minimize ? 3 : 2;
    // The thin line around the window: the bar ends before it on the right, and
    // what floats counts from behind it on the left.
    const float lines = fills_the_screen(ui) ? 0 : 2;
    return ui.width() - lines - kRightEdge - buttons * kWindowButton - (buttons - 1) * kWindowGap - kBesideRun;
}

Element title_bar(Ui& ui, const TitleBar& bar) {
    Element out = div().flex_row().items_center().h(px(look::kTitleBar)).shrink(0).pr(kRightEdge);
    out.drag_item("window").on_drag_start([&ui] { ui.window_start_drag(); });
    out.key("title-bar").on_double_click([&ui, desktop = bar.desktop] { fill_or_go_back(ui, desktop); });
    out.child(folder_button(bar));
    out.child(search_box(ui, bar));
    out.child(bamboo::spacer());
    if (bar.update && bar.room.show_update) {
        out.child(update_button(ui, bar));
        if (!bar.can_run) out.child(div().w(px(kBesideRun)).shrink(0));
    }
    if (bar.can_run) out.child(run_button(ui, bar).mx(kBesideRun));
    out.child(window_buttons(ui, bar.desktop));
    return out;
}

} // namespace guoi::window
