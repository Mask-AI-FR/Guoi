#include "settings/theme_cards.hpp"

#include "look/control.hpp"
#include "look/themes.hpp"
#include "look/widgets.hpp"
#include "settings/settings.hpp"

#include <utility>
#include <vector>

namespace guoi::settings {

namespace {

using bamboo::Color;
using bamboo::Element;
using bamboo::Ui;
using bamboo::div;
using bamboo::px;
using look::tokens;

// Four cards plus three 12 px gaps equal the 640 px column of Settings.
constexpr float kWide = 151;
constexpr float kGap = 12;

bool is_chosen(const Settings& now, const look::Theme& theme) {
    if (theme.shade == look::Shade::dark) return (now.theme != Theme::light) && now.dark_theme == theme.id;
    return (now.theme != Theme::dark) && now.light_theme == theme.id;
}

void pick(const look::Theme& theme) {
    change([&theme](Settings& next) {
        if (theme.shade == look::Shade::dark) {
            next.dark_theme = theme.id;
            if (next.theme != Theme::system) next.theme = Theme::dark;
        } else {
            next.light_theme = theme.id;
            if (next.theme != Theme::system) next.theme = Theme::light;
        }
    });
}

Element dash(float width, Color colour) { return div().w(px(width)).h(px(3)).rounded(1.5f).shrink(0).bg(colour); }

Element code_dashes(float indent, const std::vector<std::pair<float, Color>>& parts) {
    Element out = div().flex_row().gap(3).pl(indent);
    for (const auto& [width, colour] : parts) out.child(dash(width, colour));
    return out;
}

// A tiny window drawn in the theme's own colours: files on the left, code on the right.
Element mini_window(const look::Theme& theme) {
    const look::Tokens& t = theme.tokens;
    const look::CodeColours& c = theme.code;
    Element side = div().flex_col().gap(5).w(px(35)).h(px(80)).pt(17).pl(7).shrink(0);
    side.child(dash(15, t.soft)).child(dash(19, t.soft));
    side.child(div().flex_row().items_center().gap(3).mx(-5).child(div().w(px(2)).h(px(7)).rounded(1).bg(t.lead)).child(dash(17, t.text)));
    side.child(dash(13, t.soft)).child(dash(18, t.soft));

    Element code = div().flex_col().gap(5).grow().h(px(80)).pt(12).pl(9).bg(t.slab).rounded(5);
    code.child(code_dashes(0, {{14, c.keyword}, {20, c.function}, {12, c.parameter}}));
    code.child(code_dashes(8, {{11, c.keyword}, {13, c.variable}, {24, c.string}}));
    code.child(code_dashes(8, {{17, c.type}, {9, c.number}}));
    code.child(code_dashes(8, {{30, c.comment}}));
    code.child(code_dashes(8, {{12, c.keyword}, {21, c.function}, {10, c.property}}));
    code.child(code_dashes(0, {{8, c.punctuation}}));

    Element out = div().flex_row().w(px(kWide - 8)).h(px(78)).rounded(7).clip().bg(t.frame).border(1, t.edge);
    return out.child(std::move(side)).child(div().flex_col().grow().pt(8).child(std::move(code)));
}

Element card_view(Ui& ui, const look::Theme& theme, bool chosen) {
    const std::string key = look::control_key("theme", theme.id);
    const bool focused = look::shows_keyboard(ui, key);
    Element frame = div().p(2).rounded(10).border(2, chosen || focused ? tokens().here : bamboo::with_alpha(tokens().here, 0));
    frame.child(mini_window(theme));
    Element name = div().flex_row().items_center().gap(5).pl(5);
    name.child(look::label(theme.name, chosen ? tokens().text : tokens().soft, look::kSmallText));
    if (chosen) name.child(look::icon("Checkmark", 11, tokens().mark));

    Element out = div().flex_col().gap(6).w(px(kWide)).shrink(0).child(std::move(frame)).child(std::move(name));
    look::make_control(ui, out, key, [&theme] { pick(theme); });
    return out.cursor(bamboo::Cursor::Hand);
}

Element group(Ui& ui, look::Shade shade, const char* title) {
    const Settings& now = current();
    Element out = div().flex_col().gap(14).pt(2).pb(12);
    out.child(div().pl(5).child(look::label(title, tokens().soft, look::kSmallText)));
    Element cards = div().flex_row().wrap().gap(kGap);
    for (const look::Theme& theme : look::themes()) {
        if (theme.shade == shade) cards.child(card_view(ui, theme, is_chosen(now, theme)));
    }
    return out.child(std::move(cards));
}

} // namespace

Element theme_cards(Ui& ui) {
    return div().flex_col().child(group(ui, look::Shade::dark, "Dark")).child(group(ui, look::Shade::light, "Light"));
}

} // namespace guoi::settings
