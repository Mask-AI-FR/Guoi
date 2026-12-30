// From what a program asked for to the colours of the theme.
#pragma once

#include "terminal/line.hpp"

#include <bamboo/ui/color.hpp>

#include <functional>
#include <optional>

namespace guoi::terminal {

struct Paint {
    bamboo::Color letters; // can be read on what is behind them
    bamboo::Color exact;   // the same before that: pictures are made of blocks
    bamboo::Color plate;   // the same as a background: the arrow where a plate ends
    std::optional<bamboo::Color> behind; // nothing: the terminal's own background
};
[[nodiscard]] Paint paint_of(const Style& style);

// The answers to programs that ask which colours they are shown in, see
// Screen::colour. The function keeps the colours of now, for another thread.
[[nodiscard]] std::function<Colour(int number)> colours_to_tell();

} // namespace guoi::terminal
