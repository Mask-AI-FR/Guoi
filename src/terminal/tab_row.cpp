#include "terminal/tab_row.hpp"

#include "look/control.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <utility>

namespace guoi::terminal {

using bamboo::div;
using bamboo::Element;
using bamboo::px;
using bamboo::Ui;
using look::tokens;

namespace {

constexpr const char* kField = "terminal-name";
constexpr const char* kScroll = "terminal-tabs";
constexpr float kHeight = 38;
constexpr float kInner = kHeight - 1; // below the line
constexpr float kTab = 26;
constexpr float kPad = 8;
constexpr float kWheelStep = 60;
constexpr float kLongestName = 180;
constexpr float kShortestTab = 58; // "vim" can still be read beside the cross
constexpr float kFieldWidth = 150;
constexpr int kMiddleButton = 2;
// As in the row of tabs above the code: after the first try the row can scroll further.
constexpr int kTries = 2;

// The cross lies over the end of the name, so nothing moves when it comes.
Element cross(Ui& ui, std::function<void()> close) {
    Element button = div().flex_row().items_center().justify_center().w(px(16)).h(px(16)).rounded(5).bg(tokens().raise);
    button.child(look::icon("Cancel", 11, tokens().soft)).on_click(std::move(close)).press_keeps_focus();
    look::colour_when_hovered(button, tokens().pick);
    look::tip(ui, button, "Close");
    // On a layer of its own: letters are painted over everything else of a layer.
    Element out = div().absolute().right(0).top(0).h(px(kTab)).flex_row().items_center().allow_overlap().index(1).rounded(7);
    out.child(div().w(px(8)).h(px(kTab)).ignore_pointer().bg_gradient(bamboo::with_alpha(tokens().raise, 0), tokens().raise));
    return out.child(div().flex_row().items_center().h(px(kTab)).pr(4).rounded(7).bg(tokens().raise).child(std::move(button)));
}

bamboo::Color colour_of(TabView::Mark mark) {
    if (mark == TabView::Mark::running) return tokens().here;
    return mark == TabView::Mark::failed ? tokens().error : tokens().faint;
}

} // namespace

Element TabRow::name_field(Ui& ui) {
    look::Field field;
    field.key = kField;
    field.value = m_new_name;
    field.height = 24;
    field.change = callback([](TabRow& own, const std::string& name) { own.m_new_name = name; });
    field.enter = callback([](TabRow& own) { own.leave_field(true); });
    field.escape = callback([](TabRow& own) { own.leave_field(false); });
    return div().flex_row().items_center().h(px(kTab)).shrink(0).child(look::field(ui, field).w(px(kFieldWidth)));
}

Element TabRow::one(Ui& ui, const TabView& tab, bool chosen) {
    if (m_renamed == tab.id) return name_field(ui);
    Element out = div().key("terminal-tab-" + std::to_string(tab.id)).flex_row().items_center().gap(6).h(px(kTab)).min_w(px(kShortestTab)).px(10).rounded(7).shrink(0);
    if (chosen) out.bg(tokens().raise);
    if (tab.mark != TabView::Mark::none) out.child(look::icon("Play", 11, colour_of(tab.mark)));
    out.child(look::label_up_to(kLongestName, tab.name, chosen ? tokens().text : tokens().faint));
    if (tab.rang) out.child(div().w(px(6)).h(px(6)).rounded(3).shrink(0).bg(tokens().warning));
    if (m_under_pointer == tab.id) out.child(cross(ui, callback([id = tab.id](TabRow& own) { own.m_hooks.close(id); })));
    if (!chosen) look::colour_when_hovered(out, bamboo::mix(tokens().slab, tokens().raise, 0.6f));
    add_pointer(ui, out, tab);
    return out;
}

void TabRow::add_pointer(Ui& ui, Element& element, const TabView& tab) {
    const int id = tab.id;
    element.press_keeps_focus().on_click(callback([id](TabRow& own) { own.m_hooks.show(id); }));
    element.on_double_click(callback([id](TabRow& own) { own.m_hooks.begin_rename(id); }));
    element.on_pointer_button(callback([id](TabRow& own, int button, int action, int, float, float) {
        if (button != kMiddleButton) return false;
        if (action == 1) own.m_hooks.close(id);
        return true; // or the middle button starts to scroll the row
    }));
    element.on_right_click(callback([&ui, id](TabRow& own, float, float) { own.open_menu(ui, id); }));
    element.on_hover_enter(callback([id](TabRow& own) {
        if (std::exchange(own.m_under_pointer, id) != id) platform::repaint();
    }));
    element.on_hover_leave(callback([id](TabRow& own) {
        if (own.m_under_pointer != id) return;
        own.m_under_pointer = 0;
        platform::repaint();
    }));
}

void TabRow::open_menu(Ui& ui, int tab) {
    const bamboo::PointerPosition at = ui.pointer_position();
    look::open_menu(at.x, at.y, {{.words = "Rename", .icon = "Pencil", .run = callback([tab](TabRow& own) { own.m_hooks.begin_rename(tab); })},
                                 {},
                                 {.words = "Close", .run = callback([tab](TabRow& own) { own.m_hooks.close(tab); })},
                                 {.words = "Close the others", .enabled = m_count > 1, .run = callback([tab](TabRow& own) { own.m_hooks.close_others(tab); })}});
}

// ── Renaming ───────────────────────────────────────────────────────────────

void TabRow::begin_rename(Ui& ui, int tab, const std::string& name) {
    m_renamed = tab;
    m_old_name = name;
    m_new_name = name;
    m_field_was_used = false;
    look::fill_field(ui, kField, name, 0, name.size());
}

void TabRow::end_rename(bool keep) {
    const int tab = std::exchange(m_renamed, 0);
    if (tab == 0) return;
    // Nothing was changed: it goes on following its folder and its program.
    if (keep && m_new_name != m_old_name) m_hooks.rename(tab, m_new_name);
    platform::repaint();
}

// Enter or Escape: the keyboard goes back to the terminal.
void TabRow::leave_field(bool keep) {
    const int tab = m_renamed;
    end_rename(keep);
    m_hooks.show(tab);
}

// Whoever clicks elsewhere has finished: what they wrote counts.
void TabRow::follow_field(Ui& ui) {
    if (m_renamed == 0) return;
    const bool here = ui.focused_edit_key() == kField;
    if (m_field_was_used && !here) {
        platform::on_window(callback([tab = m_renamed](TabRow& own) {
            if (own.m_renamed == tab) own.end_rename(true);
        }));
    }
    m_field_was_used = m_field_was_used || here;
}

// ── The row ────────────────────────────────────────────────────────────────

void TabRow::bring_into_view(Ui& ui, bamboo::Rect tab) {
    // A name follows its folder and its program, and the window can get narrower.
    const std::pair widths(tab.w, m_room.w);
    if (std::exchange(m_widths, widths) != widths) m_tries = kTries;
    if (m_tries == 0 || m_room.w <= 0) return;
    --m_tries;
    const float before = m_room.x - tab.x;
    const float after = std::min(tab.x + tab.w - (m_room.x + m_room.w), -before);
    if (before <= 0 && after <= 0) return;
    ui.set_scroll_offset_x(kScroll, std::max(0.0f, ui.scroll_offset_x(kScroll) + (before > 0 ? -before : after)));
    platform::repaint();
}

Element TabRow::build(Ui& ui, const std::vector<TabView>& tabs, int chosen) {
    follow_field(ui);
    m_count = tabs.size();
    if (std::exchange(m_shown, chosen) != chosen) m_tries = kTries;
    // As wide as the tabs need: stretched to its room there is nothing to scroll.
    Element list = div().flex_row().items_center().gap(2).fit_width().h(px(kInner)).shrink(0);
    for (const TabView& tab : tabs) {
        Element element = one(ui, tab, tab.id == chosen);
        if (tab.id == chosen) element.on_layout(callback([&ui](TabRow& own, bamboo::Rect box) { own.bring_into_view(ui, box); }));
        list.child(std::move(element));
    }
    bamboo::ScrollOptions sideways;
    sideways.enabled = true;
    sideways.axis = bamboo::ScrollAxis::Horizontal;
    sideways.mode = bamboo::ScrollbarMode::Hidden;
    sideways.reserve_space = false;
    Element room = div().flex_col().h(px(kInner)).shrink(1).min_w(px(0)).scroll_options(sideways).scroll_key(kScroll);
    room.on_layout(callback([](TabRow& own, bamboo::Rect box) {
        // The tabs are told their places before this one is.
        if (std::exchange(own.m_room, box).w != box.w) platform::repaint();
    }));
    room.on_wheel([&ui](float x, float y) {
        ui.set_scroll_offset_x(kScroll, std::max(0.0f, ui.scroll_offset_x(kScroll) - (x + y) * kWheelStep));
        platform::repaint();
        return true;
    });
    Element bar = div().flex_row().items_center().gap(2).h(px(kInner)).px(kPad).full_width();
    bar.child(room.child(std::move(list)));
    bar.child(look::icon_button(ui, "Add", "New terminal (Ctrl Shift J)", m_hooks.add));
    bar.child(div().grow());
    bar.child(look::icon_button(ui, "ChevronDown", "Hide the terminal (Ctrl J)", m_hooks.hide));
    return div().flex_col().h(px(kHeight)).shrink(0).full_width().child(look::line_between()).child(std::move(bar));
}

} // namespace guoi::terminal
