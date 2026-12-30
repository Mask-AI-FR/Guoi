#include "look/tokens.hpp"

#include "look/file_icons.hpp"

#include <bamboo/ui/theme.hpp>

namespace guoi::look {

namespace {

using bamboo::oklch;
using bamboo::rgb;
using bamboo::rgba;

Tokens dark_tokens(Accent accent) {
    Tokens t;
    t.frame = rgb(0x1c1c1e);
    t.slab = rgb(0x131314);
    t.raise = rgb(0x29292c);
    t.pick = rgb(0x3a3a3f);
    t.lift = t.raise;
    t.lift_pick = t.pick;
    t.line = rgb(0x2d2d31);
    t.edge = rgb(0x3b3b40);
    t.text = rgb(0xe8e8ea);
    t.soft = rgb(0xa5a6ac);
    t.faint = rgb(0x898a92);
    t.band = rgba(0xffffff, 0x09);
    t.stem = rgb(0x3b3c41);
    t.here = accent == Accent::green ? rgb(0x9ac766) : rgb(0x41abfc);
    t.mark = t.here;
    t.solid = accent == Accent::green ? rgb(0x4f7d2b) : rgb(0x0b6bc2);
    t.on_solid = rgb(0xffffff);
    t.select = bamboo::with_alpha(t.here, 0.24f);
    t.found = rgba(0xd9a441, 0x46);
    t.found_now = rgba(0xd9a441, 0x8c);
    t.same = rgba(0xe8e8ea, 0x1a);
    t.pair = rgba(0xe8e8ea, 0x30);
    t.added = rgba(0x5fae4a, 0x24);
    t.added_word = rgba(0x5fae4a, 0x58);
    t.added_sign = rgb(0x8cc97a);
    t.removed = rgba(0xe5534b, 0x24);
    t.removed_word = rgba(0xe5534b, 0x58);
    t.removed_sign = rgb(0xf08a83);
    t.error = rgb(0xf0716b);
    t.warning = rgb(0xe0b050);
    t.info = rgb(0x5fb4f5);
    t.shadow = rgba(0x000000, 0x99);
    t.danger = rgb(0xb03a34);
    t.dim = rgba(0x000000, 0x66);
    return t;
}

Tokens light_tokens(Accent accent) {
    Tokens t;
    t.frame = rgb(0xf3f3f4);
    t.slab = rgb(0xffffff);
    t.raise = rgb(0xe8e8ea);
    t.pick = rgb(0xd9d9dd);
    // Nearer to the eye is lighter in both shades. Grey over white code looked
    // like something that is switched off.
    t.lift = rgb(0xfafafb);
    t.lift_pick = rgb(0xe4e4e8);
    t.line = rgb(0xe0e0e3);
    t.edge = rgb(0xcfcfd4);
    t.text = rgb(0x1d1d20);
    t.soft = rgb(0x5b5c63);
    t.faint = rgb(0x6b6c74);
    t.band = rgba(0x000000, 0x07);
    t.stem = rgb(0xd2d2d7);
    t.here = accent == Accent::green ? rgb(0x588a30) : rgb(0x0b6bc2);
    // Darker than the lines: words need more contrast than a border.
    t.mark = accent == Accent::green ? rgb(0x3d681b) : rgb(0x0b5cab);
    t.solid = accent == Accent::green ? rgb(0x4f7d2b) : rgb(0x0b6bc2);
    t.on_solid = rgb(0xffffff);
    t.select = bamboo::with_alpha(t.here, 0.22f);
    t.found = rgba(0xf2b63c, 0x55);
    t.found_now = rgba(0xf0a51e, 0xb4);
    t.same = rgba(0x1d1d20, 0x14);
    t.pair = rgba(0x1d1d20, 0x26);
    t.added = rgb(0xe9f6e6);
    t.added_word = rgb(0xbfe6b6);
    t.added_sign = rgb(0x2f7d32);
    t.removed = rgb(0xfdecec);
    t.removed_word = rgb(0xf8c5c4);
    t.removed_sign = rgb(0xb3261e);
    t.error = rgb(0xc4302b);
    t.warning = rgb(0x8a6100);
    t.info = rgb(0x0a66ba);
    t.shadow = rgba(0x000000, 0x22);
    t.danger = rgb(0xb3261e);
    t.dim = rgba(0x000000, 0x33);
    return t;
}

struct Chosen {
    Shade shade = Shade::dark;
    Accent accent = Accent::green;
    Tokens tokens = dark_tokens(Accent::green);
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

const Tokens& tokens() { return chosen().tokens; }
Shade shade() { return chosen().shade; }
Accent accent() { return chosen().accent; }

void choose(Shade shade, Accent accent) {
    Chosen& now = chosen();
    now.shade = shade;
    now.accent = accent;
    now.tokens = shade == Shade::dark ? dark_tokens(accent) : light_tokens(accent);
    give_to_bamboui(now.tokens, shade);
}

Color code_colour(syntax::Kind kind) {
    using syntax::Kind;
    const bool dark = shade() == Shade::dark;
    switch (kind) {
    case Kind::keyword: case Kind::strong: return dark ? oklch(.79f, .1f, 305) : oklch(.47f, .16f, 305);
    case Kind::function: case Kind::link: return dark ? oklch(.81f, .09f, 245) : oklch(.48f, .13f, 250);
    case Kind::type: case Kind::attribute: return dark ? oklch(.83f, .08f, 190) : oklch(.48f, .09f, 195);
    case Kind::string: case Kind::added: return dark ? oklch(.83f, .1f, 128) : oklch(.48f, .11f, 133);
    case Kind::number: case Kind::constant: return dark ? oklch(.83f, .1f, 78) : oklch(.52f, .12f, 62);
    case Kind::decorator: case Kind::tag: case Kind::removed: case Kind::error: return dark ? oklch(.78f, .1f, 22) : oklch(.52f, .15f, 22);
    case Kind::heading: return dark ? oklch(.81f, .09f, 245) : oklch(.48f, .13f, 250);
    case Kind::comment: return tokens().faint;
    case Kind::punctuation: case Kind::plain: case Kind::variable: case Kind::property: case Kind::parameter: case Kind::emphasis: return tokens().text;
    }
    return tokens().text;
}

} // namespace guoi::look
