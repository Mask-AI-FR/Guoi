#include "window/tab_row.hpp"

#include "platform/files.hpp"
#include "platform/tasks.hpp"
#include "window/small_parts.hpp"
#include "window/text_file.hpp"

#include <bamboo/core/dragdrop.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>

namespace guoi::window {

namespace {

using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

constexpr std::string_view kScroll = "tab-row";
constexpr float kPad = 8;
constexpr float kWheelStep = 60;
constexpr int kMiddleButton = 2;
constexpr float kLongestName = 260;
constexpr float kLongestFolder = 160;
// The cross covers 28 of the words, and less than 12 cannot be read.
constexpr float kReadableFolder = 28 + 12;
// To bring a tab into view. A new or a wider one makes the row longer, and how far
// it can scroll is known only after that: the first try may fall short, the second
// one gets there.
constexpr int kTries = 2;
// Layers: without them the letters below shine through.
constexpr int kAboveNames = 1;
constexpr int kDragged = 2;

std::string key_of(int tab) { return "tab-" + std::to_string(tab); }
int tab_of(std::string_view key) { return key.starts_with("tab-") ? std::atoi(std::string(key.substr(4)).c_str()) : 0; }

bool is_unsaved(const Tab& tab) {
    TextFile* file = tab.page ? tab.page->text_file() : nullptr;
    return file && file->unsaved();
}

// Somebody deleted the file; the text here is the only one left.
bool is_gone(const Tab& tab) {
    TextFile* file = tab.page ? tab.page->text_file() : nullptr;
    return file && file->gone();
}

Element icon_of(const Tab& tab, const std::string& name) {
    if (tab.kind == TabKind::settings) return look::icon("Settings", 15, tokens().soft);
    if (tab.kind == TabKind::difference || tab.kind == TabKind::comparison) return look::icon("BranchCompare", 15, tokens().soft);
    return look::file_icon(tab.path.empty() ? "new.txt" : name, 16);
}

// The cross lies over the end of the name, so nothing moves when it comes.
// `below` is the colour of the tab it lies on.
Element cross(Ui& ui, bamboo::Color below, std::function<void()> close) {
    Element button = div().flex_row().items_center().justify_center().w(px(20)).h(px(20)).rounded(6).bg(below);
    button.child(look::icon("Cancel", 11, tokens().soft));
    button.on_click(std::move(close)).ignore_drag();
    hover_colour(button, tokens().pick);
    look::tip(ui, button, "Close");
    Element out = div().absolute().right(0).top(0).h(px(28)).flex_row().items_center().allow_overlap().rounded(7).index(kAboveNames);
    out.child(div().w(px(14)).h(px(28)).ignore_pointer().bg_gradient(bamboo::with_alpha(below, 0), below));
    out.child(div().flex_row().items_center().h(px(28)).pr(4).rounded(7).bg(below).child(std::move(button)));
    return out;
}

// A press alone is no drag yet, it may become a click.
bool is_dragging() { return bamboo::dragdrop::active() && std::fabs(bamboo::dragdrop::dx()) > bamboo::DragSession::kThreshold; }

bool is_dragged(const Tab& tab) { return is_dragging() && bamboo::dragdrop::item() == key_of(tab.id); }
// Another one is held over it and would come to stand beside it.
bool takes_dragged(const Tab& tab) { return is_dragging() && !is_dragged(tab) && bamboo::dragdrop::target() == key_of(tab.id); }

// Nothing of a dragged tab may stand between the pointer and the tabs below it,
// or none of them would know that it can land there.
Element part_of(const Tab& tab, Element element) { return is_dragged(tab) ? Element(element.ignore_pointer()) : element; }

// How a tab stands there at this moment.
struct Standing {
    bool chosen = false;
    bool has_cross = false;
};

// A short one goes as a whole when the cross comes: half a letter of it would
// look like a sign that means something. The tip has all of the path.
Element folder_of(const TabName& name, const Standing& standing) {
    Element out = look::label_up_to(kLongestFolder, name.folder, tokens().faint, look::kSmallText);
    if (standing.has_cross && look::room_for(name.folder, look::kSmallText).width < kReadableFolder) out.opacity(0);
    return out;
}

// The name with its picture and its signs.
Element words_of(const Tab& tab, const TabName& name, const Standing& standing) {
    // A guest is a little paler: the next click in the tree takes its place.
    const bamboo::Color shown = tab.guest ? tokens().soft : tokens().text;
    const bamboo::Color colour = is_gone(tab) ? tokens().error : standing.chosen ? shown : tokens().faint;
    Element out = part_of(tab, div().flex_row().items_center().gap(8).h(px(28)).shrink(0));
    out.child(part_of(tab, icon_of(tab, name.name)));
    out.child(part_of(tab, look::label_up_to(kLongestName, name.name, colour)));
    if (!name.folder.empty()) out.child(part_of(tab, folder_of(name, standing)));
    if (is_gone(tab)) out.child(part_of(tab, look::label("deleted", tokens().error, look::kSmallText)));
    if (is_unsaved(tab)) out.child(part_of(tab, div().w(px(7)).h(px(7)).rounded(3.5f).mx(1).shrink(0).bg(tokens().soft)));
    return out;
}

// Where a dragged tab would land.
Element landing_line(bool before) {
    Element out = div().absolute().top(4).w(px(2)).h(px(20)).rounded(1).bg(tokens().here).allow_overlap().ignore_pointer();
    if (before) out.left(-2);
    else out.right(-2);
    return out;
}

} // namespace

Element TabRow::one(Ui& ui, const Tab& tab, const TabName& name, bool chosen) {
    const bool dragged = is_dragged(tab);
    const bool has_cross = m_under_pointer == tab.id && !is_dragging();
    Element words = words_of(tab, name, {.chosen = chosen, .has_cross = has_cross});
    // On the words and not on the tab, which watches the pointer for its cross.
    if (!tab.path.empty() && !is_dragging()) look::tip(ui, words, platform::shown(tab.path));

    Element out = part_of(tab, div().key(key_of(tab.id)).flex_row().items_center().h(px(28)).px(10).rounded(7).shrink(0));
    const bamboo::Color below = chosen || dragged ? tokens().raise : bamboo::mix(tokens().slab, tokens().raise, 0.6f);
    // Its menu lies between it and the pointer: without its own colour only the
    // cross would keep one, and nobody sees which tab the menu belongs to.
    if (chosen || dragged || has_cross) out.bg(below);
    else hover_colour(out, below);
    if (chosen) out.child(div().absolute().left(10).right(10).bottom(-5).h(px(2)).rounded(1).bg(tokens().lead).ignore_pointer().allow_overlap());
    if (dragged) out.index(kDragged);
    out.child(std::move(words));
    if (has_cross) out.child(cross(ui, below, [this, id = tab.id] { m_hooks.close(id); }));
    if (takes_dragged(tab)) out.child(landing_line(bamboo::dragdrop::side() == bamboo::DropSide::Before));
    add_pointer(ui, out, tab.id);
    return out;
}

void TabRow::add_pointer(Ui& ui, Element& element, int tab) {
    element.on_click([this, tab] { m_hooks.show(tab); });
    element.on_double_click([this, tab] { m_hooks.keep(tab); });
    element.on_pointer_button([this, tab](int button, int action, int, float, float) {
        if (button != kMiddleButton) return false;
        if (action == 1) m_hooks.close(tab);
        return true; // or the middle button starts to scroll the row
    });
    element.on_right_click([this, tab, &ui](float, float) {
        const bamboo::PointerPosition at = ui.pointer_position();
        m_hooks.menu(tab, at.x, at.y);
    });
    element.on_hover_enter([this, tab] {
        m_under_pointer = tab;
        platform::repaint();
    });
    element.on_hover_leave([this, tab] {
        if (m_under_pointer != tab) return;
        m_under_pointer = 0;
        platform::repaint();
    });
}

void TabRow::dropped(const Tabs& tabs, const bamboo::DropEvent& drop) {
    const int moved = tab_of(drop.item);
    const int target = tab_of(drop.target);
    if (moved == 0 || target == 0 || moved == target) return;
    // Counted without the tab that moves: that is where it goes in.
    int place = 0;
    for (const Tab& tab : tabs.all()) {
        if (tab.id == target) break;
        if (tab.id != moved) ++place;
    }
    m_hooks.move(moved, drop.side == bamboo::DropSide::After ? place + 1 : place);
}

void TabRow::bring_into_view(Ui& ui, bamboo::Rect tab) {
    // The dot of unsaved words makes a tab wider, and the window can get narrower.
    const std::pair widths(tab.w, m_room.w);
    if (std::exchange(m_widths, widths) != widths) m_tries = kTries;
    if (m_tries == 0 || m_room.w <= 0) return;
    const float before = m_room.x + kPad - tab.x;
    // Of a tab that is wider than the room its beginning can be read.
    const float after = std::min(tab.x + tab.w - (m_room.x + m_room.w - kPad), -before);
    if (before <= 0 && after <= 0) {
        m_tries = 0; // or the next turn of the wheel would be taken back
        return;
    }
    --m_tries;
    ui.set_scroll_offset_x(kScroll, std::max(0.0f, ui.scroll_offset_x(kScroll) + (before > 0 ? -before : after)));
    platform::repaint();
}

Element TabRow::build(Ui& ui, Tabs& tabs) {
    const Tab* current = tabs.current();
    const int shown = current ? current->id : 0;
    if (std::exchange(m_shown, shown) != shown) m_tries = kTries;

    // As wide as the tabs need: stretched to its room there is nothing to scroll.
    Element row = div().flex_row().items_center().gap(2).fit_width().h(px(look::kTabBar)).px(kPad).shrink(0).drag_bounds();
    const std::vector<TabName> names = tabs.names();
    for (std::size_t i = 0; i < tabs.all().size(); ++i) {
        const Tab& tab = tabs.all()[i];
        Element element = one(ui, tab, names[i], tab.id == shown);
        element.drag_item(key_of(tab.id)).drag_axis(bamboo::DragAxis::Horizontal);
        element.drop_target("tab-*", [this, &tabs](const bamboo::DropEvent& drop) { dropped(tabs, drop); });
        if (tab.id == shown) element.on_layout([this, &ui](bamboo::Rect box) { bring_into_view(ui, box); });
        row.child(std::move(element));
    }
    bamboo::ScrollOptions sideways;
    sideways.enabled = true;
    sideways.axis = bamboo::ScrollAxis::Horizontal;
    sideways.mode = bamboo::ScrollbarMode::Hidden;
    sideways.reserve_space = false;
    Element out = div().flex_col().h(px(look::kTabBar)).shrink(0).scroll_options(sideways).scroll_key(kScroll);
    out.on_layout([this](bamboo::Rect box) {
        // The tabs are told their places before this one is.
        if (std::exchange(m_room, box).w != box.w) platform::repaint();
    });
    // A mouse has one wheel, and there is nothing to scroll down here.
    out.on_wheel([&ui](float x, float y) {
        ui.set_scroll_offset_x(kScroll, std::max(0.0f, ui.scroll_offset_x(kScroll) - (x + y) * kWheelStep));
        platform::repaint();
        return true;
    });
    return out.child(std::move(row));
}

} // namespace guoi::window
