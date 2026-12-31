#include "look/themes.hpp"

#include <algorithm>
#include <vector>

namespace guoi::look {

namespace {

using bamboo::rgb;
using bamboo::rgba;

constexpr Color rgba32(std::uint32_t hex) { return rgba(hex >> 8, static_cast<std::uint8_t>(hex & 0xff)); }

std::array<Color, 16> sixteen(const std::array<std::uint32_t, 16>& hexes) {
    std::array<Color, 16> out{};
    for (std::size_t i = 0; i < hexes.size(); ++i) out[i] = rgb(hexes[i]);
    return out;
}

std::vector<Theme> build_all() {
    std::vector<Theme> out;
    const auto add_shade = [&](Shade wanted) {
        for (const detail::Palette& p : detail::own_palettes()) {
            if (p.shade == wanted) out.push_back(detail::make_theme(p));
        }
        for (const detail::Palette& p : detail::known_palettes()) {
            if (p.shade == wanted) out.push_back(detail::make_theme(p));
        }
    };
    add_shade(Shade::dark);
    add_shade(Shade::light);
    return out;
}

} // namespace

namespace detail {

Theme make_theme(const Palette& p) {
    const bool dark = p.shade == Shade::dark;
    Tokens t;
    t.frame = rgb(p.frame);
    t.slab = rgb(p.slab);
    t.raise = rgb(p.raise);
    t.pick = rgb(p.pick);
    t.lift = rgb(p.lift);
    t.lift_pick = rgb(p.lift_pick);
    t.line = rgb(p.line);
    t.edge = rgb(p.edge);
    t.text = rgb(p.text);
    t.soft = rgb(p.soft);
    t.faint = rgb(p.faint);
    t.here = rgb(p.here);
    t.mark = rgb(p.mark);
    t.lead = p.lead ? rgb(p.lead) : t.here;
    t.folder = p.folder ? rgb(p.folder) : bamboo::mix(t.soft, t.here, 0.75f);
    t.solid = rgb(p.solid);
    t.on_solid = rgb(p.on_solid);
    t.added_sign = rgb(p.green);
    t.removed_sign = rgb(p.red);
    t.error = t.removed_sign;
    t.warning = rgb(p.warning);
    t.info = rgb(p.info);
    t.danger = rgb(p.danger);
    t.band = rgba(p.text, dark ? 0x0b : 0x0a);
    t.stem = bamboo::mix(t.slab, t.text, dark ? 0.2f : 0.17f);
    t.select = rgba(p.here, dark ? 0x42 : 0x33);
    t.found = rgba32(p.found);
    t.found_now = rgba32(p.found_now);
    t.same = rgba(p.text, 0x14);
    t.pair = rgba(p.text, dark ? 0x2e : 0x26);
    t.added = rgba(p.green, dark ? 0x1a : 0x1f);
    t.added_word = rgba(p.green, dark ? 0x42 : 0x47);
    t.removed = rgba(p.red, dark ? 0x1c : 0x1a);
    t.removed_word = rgba(p.red, dark ? 0x45 : 0x3b);
    t.shadow = dark ? rgba(0x000000, 0x99) : rgba(0x000000, 0x22);
    t.dim = dark ? rgba(0x000000, 0x66) : rgba(0x000000, 0x33);

    CodeColours code{
        .keyword = rgb(p.keyword),
        .function = rgb(p.function),
        .type = rgb(p.type),
        .string = rgb(p.string),
        .number = rgb(p.number),
        .constant = rgb(p.constant),
        .parameter = rgb(p.parameter),
        .property = rgb(p.property),
        .variable = rgb(p.variable),
        .tag = rgb(p.tag),
        .attribute = rgb(p.attribute),
        .decorator = rgb(p.decorator),
        .punctuation = rgb(p.punctuation),
        .comment = rgb(p.comment),
    };
    return Theme{p.id, p.name, p.shade, t, code, sixteen(p.term_letters), sixteen(p.term_behind)};
}

} // namespace detail

std::span<const Theme> themes() {
    static const std::vector<Theme> all = build_all();
    return all;
}

const Theme* find_theme(std::string_view id) {
    const auto all = themes();
    const auto found = std::ranges::find(all, id, &Theme::id);
    return found == all.end() ? nullptr : &*found;
}

} // namespace guoi::look
