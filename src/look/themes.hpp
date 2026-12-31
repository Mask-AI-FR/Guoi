// The built-in themes: six of our own and ten well-known ones. Every colour is
// checked so that all words of the app stay readable (tests/look/contrast_test.cpp).
#pragma once

#include "look/tokens.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace guoi::look {

struct CodeColours {
    Color keyword;
    Color function;
    Color type;
    Color string;
    Color number;
    Color constant;
    Color parameter;
    Color property;
    Color variable;
    Color tag;
    Color attribute;
    Color decorator;
    Color punctuation;
    Color comment;
};

struct Theme {
    std::string_view id;
    std::string_view name;
    Shade shade = Shade::dark;
    Tokens tokens;
    CodeColours code;
    std::array<Color, 16> terminal_letters;
    std::array<Color, 16> terminal_behind;
};

inline constexpr std::string_view kDefaultDark = "guoi-dark";
inline constexpr std::string_view kDefaultLight = "guoi-light";

// All themes in the order Settings shows them: dark ones first, then light ones.
[[nodiscard]] std::span<const Theme> themes();
// Nothing when `id` is unknown.
[[nodiscard]] const Theme* find_theme(std::string_view id);
[[nodiscard]] const Theme& current_theme();

namespace detail {

// Compact description used by themes_own.cpp and themes_known.cpp to build Theme values.
struct Palette {
    std::string_view id;
    std::string_view name;
    Shade shade = Shade::dark;
    std::uint32_t frame = 0, slab = 0, raise = 0, pick = 0, lift = 0, lift_pick = 0, line = 0, edge = 0;
    std::uint32_t text = 0, soft = 0, faint = 0, here = 0, mark = 0, solid = 0;
    std::uint32_t on_solid = 0xffffff;
    std::uint32_t lead = 0;   // 0: same as `here`
    std::uint32_t folder = 0; // 0: mixed from `soft` and `here`
    std::uint32_t green = 0, red = 0, warning = 0, info = 0, danger = 0;
    std::uint32_t found = 0, found_now = 0; // 0xrrggbbaa
    std::uint32_t keyword = 0, function = 0, type = 0, string = 0, number = 0, constant = 0;
    std::uint32_t parameter = 0, property = 0, variable = 0, tag = 0, attribute = 0, decorator = 0, punctuation = 0, comment = 0;
    std::array<std::uint32_t, 16> term_letters{};
    std::array<std::uint32_t, 16> term_behind{};
};

[[nodiscard]] Theme make_theme(const Palette& p);
[[nodiscard]] std::span<const Palette> own_palettes();
[[nodiscard]] std::span<const Palette> known_palettes();

} // namespace detail

} // namespace guoi::look
