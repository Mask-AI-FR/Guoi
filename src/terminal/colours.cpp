#include "terminal/colours.hpp"

#include "look/tokens.hpp"
#include "terminal/screen.hpp"

#include <array>
#include <memory>

namespace guoi::terminal {

namespace {

using bamboo::Color;

constexpr float kWeaker = 0.4f; // how much of the background is in weak words

// Numbers 16 to 231 are a cube with six steps for each part, the rest is grey.
Color from_table(int number) {
    if (number >= 232) {
        const auto grey = static_cast<std::uint8_t>(8 + 10 * (number - 232));
        return {grey, grey, grey};
    }
    const auto part = [](int step) { return static_cast<std::uint8_t>(step == 0 ? 0 : 55 + 40 * step); };
    const int place = number - 16;
    return {part(place / 36), part(place / 6 % 6), part(place % 6)};
}

Color letters_of(const Colour& colour, bool bold) {
    if (colour.kind == Colour::Kind::exact) return {colour.red, colour.green, colour.blue};
    if (colour.kind == Colour::Kind::usual) return bold ? look::tokens().text : look::tokens().soft;
    if (colour.red >= 16) return from_table(colour.red);
    // There is only one weight of the code font, so bold words are brighter.
    return look::terminal_letters(bold && colour.red < 8 ? colour.red + 8 : colour.red);
}

Color behind_of(const Colour& colour) {
    if (colour.kind == Colour::Kind::exact) return {colour.red, colour.green, colour.blue};
    if (colour.kind == Colour::Kind::usual) return look::tokens().slab;
    return colour.red >= 16 ? from_table(colour.red) : look::terminal_behind(colour.red);
}

} // namespace

Paint paint_of(const Style& style) {
    Paint out;
    if (style.swapped) {
        // The usual letters become a light plate, the others their own background.
        const Color plate = style.letters.kind == Colour::Kind::usual ? look::tokens().text : behind_of(style.letters);
        const Color words = style.behind.kind == Colour::Kind::usual ? look::tokens().slab : letters_of(style.behind, false);
        out = {words, words, behind_of(style.behind), plate};
    } else {
        const Color words = letters_of(style.letters, style.bold);
        const Color plate = style.letters.kind == Colour::Kind::usual ? words : behind_of(style.letters);
        out = {words, words, plate, std::nullopt};
        if (style.behind.kind != Colour::Kind::usual) out.behind = behind_of(style.behind);
    }
    const Color ground = out.behind.value_or(look::tokens().slab);
    if (style.weak) out.letters = out.exact = bamboo::mix(out.letters, ground, kWeaker);
    out.letters = look::readable(out.letters, ground);
    return out;
}

std::function<Colour(int number)> colours_to_tell() {
    auto known = std::make_shared<std::array<Colour, Screen::kCaret + 1>>();
    const auto exact = [](Color colour) { return Colour{Colour::Kind::exact, colour.r, colour.g, colour.b}; };
    for (int number = 0; number < 256; ++number) {
        (*known)[static_cast<std::size_t>(number)] = exact(number < 16 ? look::terminal_letters(number) : from_table(number));
    }
    (*known)[Screen::kLetters] = exact(look::tokens().soft);
    (*known)[Screen::kBehind] = exact(look::tokens().slab);
    (*known)[Screen::kCaret] = exact(look::tokens().here);
    return [known](int number) { return number >= 0 && number < static_cast<int>(known->size()) ? (*known)[static_cast<std::size_t>(number)] : Colour{}; };
}

} // namespace guoi::terminal
