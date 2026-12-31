// Words, buttons and the small signs beside them.
#include "look/control.hpp"
#include "look/widgets.hpp"
#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <cmath>

namespace guoi::look {

using bamboo::div;
using bamboo::px;

namespace {

struct Paint {
    Color behind;
    Color hovered;
    Color words;
};

Paint paint_of(const Button& button) {
    const Tokens& t = tokens();
    if (button.quiet) return {bamboo::with_alpha(t.raise, 0), t.raise, t.soft};
    if (!button.main) {
        const Color behind = button.raised ? t.pick : t.raise;
        const Color hovered = button.raised ? bamboo::mix(t.pick, t.soft, 0.25f) : t.pick;
        return {behind, hovered, button.risky ? t.error : t.text};
    }
    // Grey until it can be pressed. Half see-through its words were pale on pale
    // in the light look, and they are read then: they say what is going to happen.
    if (!button.enabled) {
        const Color behind = button.raised ? t.pick : t.raise;
        return {behind, behind, t.faint};
    }
    // Darker, not lighter: the white words must stay easy to read.
    const Color behind = button.risky ? t.danger : t.solid;
    return {behind, bamboo::mix(behind, bamboo::colors::black, 0.14f), t.on_solid};
}

// The border is always there, in the colour of the button, so the accent
// colour appears without moving a pixel. A filled button has no colour left
// for that (a light edge on it looks broken), so it grows a little.
void show_keyboard(Element& out, const Button& button, const Paint& paint, bool here) {
    out.border(kFocusBorder, here && !button.main ? tokens().here : paint.behind);
    if (here && button.main) out.anim_scale(1.06f).bg(paint.hovered).border_color(paint.hovered);
}

} // namespace

Element label(std::string_view words, Color colour, float size) {
    return bamboo::text(text::all_seen(words)).text_size(size).text_color(colour).text_selectable(false).ellipsis();
}

bamboo::txt::Metrics room_for(std::string_view words, float size, float most) {
    return bamboo::txt::api::measure(text::all_seen(words), size, most, kTextFont, bamboo::FontWeight::Regular, false);
}

Element label_up_to(float most, std::string_view words, Color colour, float size) {
    const float width = std::ceil(room_for(words, size).width) + 1;
    return label(words, colour, size).w(px(std::min(width, most))).shrink(0);
}

Element button(Ui& ui, const Button& button) {
    const Paint paint = paint_of(button);
    const float side = (button.small ? 9.0f : 12.0f) - kFocusBorder;
    Element out = div().flex_row().items_center().justify_center().gap(button.small ? 5 : 6).shrink(0);
    out.h(px(button.small ? 25 : 29)).px(side).rounded(button.small ? 7 : 8).bg(paint.behind);
    if (!button.icon.empty()) {
        out.pl(side - 3).child(icon(button.icon, 14, paint.words).shrink(0));
    }
    if (!button.words.empty()) out.child(label(button.words, paint.words, button.small ? 12.5f : kTextSize));
    tip(ui, out, button.tip);
    if (!button.enabled && !button.main) out.opacity(0.45f); // the main one has its own colours for that
    if (!button.enabled || !button.click) return out.border(kFocusBorder, paint.behind);

    const std::string key = control_key("button", button.words.empty() ? button.tip : button.words);
    make_control(ui, out, key, button.click);
    show_keyboard(out, button, paint, shows_keyboard(ui, key));
    out.cursor(bamboo::Cursor::Hand);
    colour_when_hovered(out, paint.hovered);
    return out;
}

Element icon_button(Ui& ui, std::string_view name, std::string_view words, std::function<void()> click, bool on) {
    const Tokens& t = tokens();
    const Color behind = on ? t.raise : bamboo::with_alpha(t.raise, 0);
    Element out = div().flex_row().items_center().justify_center().w(px(28)).h(px(28)).rounded(7).shrink(0);
    out.bg(behind).border(kFocusBorder, behind).child(icon(name, 15, on ? t.text : t.soft));
    tip(ui, out, std::string(words));
    if (!click) return out.opacity(0.45f);

    const std::string key = control_key("icon", words.empty() ? name : words);
    make_control(ui, out, key, std::move(click));
    if (shows_keyboard(ui, key)) out.border_color(t.here);
    out.cursor(bamboo::Cursor::Hand);
    colour_when_hovered(out, on ? t.pick : t.raise);
    return out;
}

Element key_cap(std::string_view words, bool raised) {
    const Tokens& t = tokens();
    Element out = div().flex_row().items_center().h(px(18)).px(5).rounded(5).shrink(0).bg(raised ? t.pick : t.raise);
    out.child(label(words, raised ? t.text : t.soft, 11));
    return out;
}

Element badge(std::string_view words) {
    const Tokens& t = tokens();
    const float width = std::max(14.0f, std::ceil(bamboo::txt::api::measure(words, 10).width) + 7);
    // On a layer of its own: bamboui draws an icon over everything beside it.
    Element out = div().absolute().right(1).top(1).w(px(width)).h(px(14)).rounded(7).bg(t.frame).index(1).ignore_pointer();
    out.flex_row().items_center().justify_center().child(label(words, t.mark, 10).shrink(0));
    return out;
}

Element line_between() { return div().h(px(1)).full_width().shrink(0).bg(tokens().line); }

} // namespace guoi::look
