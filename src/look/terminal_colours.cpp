#include "look/themes.hpp"
#include "look/tokens.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace guoi::look {

namespace {

// How bright a colour is for the eye, from 0 to 1 (WCAG 2).
float light_of(Color colour) {
    static const std::array<float, 256> kLinear = [] {
        std::array<float, 256> out{};
        for (std::size_t i = 0; i < out.size(); ++i) {
            const float part = static_cast<float>(i) / 255;
            out[i] = part <= 0.04045f ? part / 12.92f : std::pow((part + 0.055f) / 1.055f, 2.4f);
        }
        return out;
    }();
    return 0.2126f * kLinear[colour.r] + 0.7152f * kLinear[colour.g] + 0.0722f * kLinear[colour.b];
}

constexpr float kReadable = 4.5f;

// The least change towards `end` that is enough, or `end` itself.
Color towards(Color words, Color end, Color behind) {
    float enough = 1;
    for (float low = 0, step = 0.5f; step > 0.02f; step /= 2) {
        if (contrast(bamboo::mix(words, end, low + step), behind) >= kReadable) enough = low + step;
        else low += step;
    }
    return bamboo::mix(words, end, enough);
}

} // namespace

Color terminal_letters(int number) {
    return current_theme().terminal_letters[static_cast<std::size_t>(std::clamp(number, 0, 15))];
}

Color terminal_behind(int number) {
    return current_theme().terminal_behind[static_cast<std::size_t>(std::clamp(number, 0, 15))];
}

float contrast(Color words, Color behind) {
    const float first = light_of(words);
    const float second = light_of(behind);
    return (std::max(first, second) + 0.05f) / (std::min(first, second) + 0.05f);
}

Color readable(Color words, Color behind) {
    if (contrast(words, behind) >= kReadable) return words;
    // Light words stay light, as long as that can be enough.
    const bool lighter = light_of(words) >= light_of(behind);
    const Color first = lighter ? bamboo::colors::white : bamboo::colors::black;
    const Color second = lighter ? bamboo::colors::black : bamboo::colors::white;
    return towards(words, contrast(first, behind) >= kReadable ? first : second, behind);
}

} // namespace guoi::look
