#include "look/tokens.hpp"

#include "look/themes.hpp"

#include <bamboo/ui/theme.hpp>

namespace guoi::look {

namespace {

struct Chosen {
    const Theme* theme = find_theme(kDefaultDark);
    Accent accent = Accent::blue;
};

Chosen& chosen() {
    static Chosen value;
    return value;
}

void give_to_bamboui(const Tokens& t, Shade shade) {
    bamboo::Theme theme = shade == Shade::dark ? bamboo::Theme::dark() : bamboo::Theme::light();
    theme.bg = t.frame;
    theme.surface = t.slab;
    theme.surface_alt = t.raise;
    theme.fg = t.text;
    theme.fg_muted = t.soft;
    theme.border = t.line;
    theme.primary = t.solid;
    theme.primary_fg = t.on_solid;
    theme.danger = t.error;
    theme.success = t.added_sign;
    theme.editor_bg = t.slab;
    theme.scrollbar_thumb = bamboo::with_alpha(t.soft, 0.35f);
    theme.scrollbar_thumb_hover = bamboo::with_alpha(t.soft, 0.6f);
    theme.scrollbar_track = bamboo::colors::transparent;
    theme.shadow_color = t.shadow;
    theme.font_size = kTextSize;
    theme.radius_sm = 6;
    theme.radius_md = 8;
    theme.radius_lg = 10;
    theme.radius_xl = 12;
    theme.radius_panel = 12;
    theme.radius_input = 8;
    bamboo::Theme::set(theme);
}

} // namespace

const Theme& current_theme() { return *chosen().theme; }
const Tokens& tokens() { return current_theme().tokens; }
Shade shade() { return current_theme().shade; }
Accent accent() { return chosen().accent; }
std::string_view theme_id() { return current_theme().id; }

void choose(std::string_view id) {
    const Theme* found = find_theme(id);
    const Theme& next = found ? *found : *find_theme(kDefaultDark);
    chosen().theme = &next;
    give_to_bamboui(next.tokens, next.shade);
}

void choose(Shade shade, Accent accent) {
    chosen().accent = accent;
    choose(shade == Shade::dark ? kDefaultDark : kDefaultLight);
}

Color code_colour(syntax::Kind kind) {
    using syntax::Kind;
    const CodeColours& c = current_theme().code;
    switch (kind) {
    case Kind::keyword: case Kind::strong: return c.keyword;
    case Kind::function: case Kind::link: case Kind::heading: return c.function;
    case Kind::type: return c.type;
    case Kind::attribute: return c.attribute;
    case Kind::string: case Kind::added: return c.string;
    case Kind::number: return c.number;
    case Kind::constant: return c.constant;
    case Kind::decorator: return c.decorator;
    case Kind::tag: case Kind::removed: case Kind::error: return c.tag;
    case Kind::parameter: return c.parameter;
    case Kind::property: return c.property;
    case Kind::punctuation: return c.punctuation;
    case Kind::comment: return c.comment;
    case Kind::plain: case Kind::variable: case Kind::emphasis: return c.variable;
    }
    return c.variable;
}

} // namespace guoi::look
