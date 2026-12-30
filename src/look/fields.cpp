#include "look/fields.hpp"

#include "keys/keys.hpp"
#include "look/control.hpp"
#include "look/widgets.hpp"
#include "platform/tasks.hpp"

#include <algorithm>
#include <unordered_map>

namespace guoi::look {

using bamboo::div;
using bamboo::px;

namespace {

constexpr float kSide = 9;

struct FieldKeys {
    std::function<bool(int, int)> look;
    std::function<void()> enter; // for Ctrl+Enter
    std::function<void()> clear; // for Escape, while there is something to clear
};

struct Known {
    std::uint32_t build = 0;
    std::unordered_map<std::string, FieldKeys> fields;
};

// The fields of the view on screen, by key. A new build starts it again, so it
// never calls a view that is gone.
Known& known() {
    static Known value;
    return value;
}

void remember(const Field& field, std::function<void()> clear) {
    Known& now = known();
    const std::uint32_t build = bamboo::detail::frame().generation();
    if (now.build != build) now = {build, {}};
    FieldKeys& keys = now.fields[field.key];
    keys.look = field.look_at_key;
    if (field.many_lines) keys.enter = field.enter;
    if (field.clears && !field.value.empty()) keys.clear = std::move(clear);
}

std::function<void()> clearer(Ui& ui, const Field& field) {
    return [&ui, key = field.key, change = field.change] {
        if (change) change({});
        ui.edit_text(key, {}, 0, 0);
        platform::repaint();
    };
}

float line_height(const Field& field) { return field.many_lines ? 1.45f : 1.2f; }

// Space above the text: one line sits in the middle, many start at the top.
float above(const Field& field) {
    if (field.many_lines) return 8;
    const float inside = field.height - 2 * kFocusBorder;
    return std::max(0.0f, (inside - kTextSize * line_height(field)) / 2);
}

Element text_of(const Field& field) {
    Element out = bamboo::text(field.value).key(field.key).editable().edit_mirror_text().ime_enabled();
    out.text_size(kTextSize).text_color(tokens().text).leading(line_height(field)).line_clamp(0);
    out.pt(above(field)).pb(above(field)).pr(2);
    if (field.many_lines) {
        out.multiline().text_wrap(bamboo::TextWrap::Wrap).full_width().grow();
    } else {
        out.text_wrap(bamboo::TextWrap::NoWrap).min_w(bamboo::pct(100));
    }
    if (field.change) out.on_text_change(field.change);
    return out;
}

// The part that moves under the text when it is longer than the field.
Element window_on(const Field& field, Element text) {
    bamboo::ScrollOptions options;
    options.enabled = true;
    options.axis = field.many_lines ? bamboo::ScrollAxis::Vertical : bamboo::ScrollAxis::Horizontal;
    options.mode = field.many_lines ? bamboo::ScrollbarMode::Auto : bamboo::ScrollbarMode::Hidden;
    options.width = kScrollBar;
    options.reserve_space = false;
    Element out = div().flex_col().grow().min_w(px(0)).h(bamboo::pct(100)).items_start().clip();
    out.scroll_options(options).scroll_key(field.key + "::scroll");
    out.child(std::move(text));
    if (field.value.empty() && !field.hint.empty()) {
        Element hint = label(field.hint, tokens().faint).leading(line_height(field)).ignore_pointer();
        out.child(hint.absolute().left(0).right(0).top(above(field)));
    }
    return out;
}

Element small_cross(Ui& ui, std::function<void()> clear) {
    Element out = div().flex_row().items_center().justify_center().w(px(19)).h(px(19)).rounded(5).shrink(0);
    out.press_keeps_focus().child(icon("Cancel", 12, tokens().soft)).on_click(std::move(clear)).cursor(bamboo::Cursor::Hand);
    tip(ui, out, "Clear");
    colour_when_hovered(out, tokens().raise);
    return out;
}

} // namespace

bool key_in_field(const Ui& ui, int key, int mods) {
    const auto found = known().fields.find(std::string(ui.focused_edit_key()));
    if (found == known().fields.end()) return false;
    const FieldKeys keys = found->second; // a copy: what runs may change the list
    if (keys.look && keys.look(key, mods)) return true;
    const bool enter = key == keys::kEnter || key == keys::kNumberPadEnter;
    if (enter && mods == keys::kCtrl && keys.enter) {
        keys.enter();
        return true;
    }
    if (key != keys::kEscape || mods != 0 || !keys.clear) return false;
    keys.clear();
    return true;
}

Element field(Ui& ui, const Field& field) {
    const Tokens& t = tokens();
    const bool here = ui.focused_edit_key() == field.key;
    const float border = here || !field.problem.empty() ? kFocusBorder : 1.0f;
    const Color edge = !field.problem.empty() ? t.error : (here ? t.here : t.line);
    const auto clear = clearer(ui, field);
    remember(field, clear);

    // The space inside gives back what the border takes, so nothing moves.
    const float give = kFocusBorder - border;
    Element out = div().flex_row().gap(7).h(px(field.height)).min_w(px(0)).rounded(8).bg(t.slab).border(border, edge);
    out.pl(kSide - 1 + give).pr(give + (field.many_lines ? 2 : 5)).py(give).cursor(bamboo::Cursor::IBeam);
    if (!field.many_lines) out.items_center();
    if (!field.icon.empty()) out.child(icon(field.icon, 14, t.faint).shrink(0));
    out.child(window_on(field, text_of(field)));
    if (field.clears && !field.value.empty()) out.child(small_cross(ui, clear));
    // A click on the icon or the edge means the text too. One in the text has
    // put the caret where it belongs already.
    out.on_click([&ui, key = field.key] { if (ui.focused_edit_key() != key) ui.focus_edit(key); });
    if (field.enter && !field.many_lines) out.on_enter(field.enter);
    if (field.escape) out.on_escape(field.escape);
    return out;
}

void fill_field(Ui& ui, const std::string& key, const std::string& text, std::size_t from, std::size_t to) {
    ui.edit_text(key, text, static_cast<std::uint32_t>(from), static_cast<std::uint32_t>(to));
    platform::repaint();
}

} // namespace guoi::look
