#include "look/tokens.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace guoi::look {

namespace {

using Sixteen = std::array<std::uint32_t, 16>;

// Calm ones, close to the colours of the code.
constexpr Sixteen kDarkLetters = {0x131314, 0xf0716b, 0x9ac766, 0xe0b050, 0x6cb3f5, 0xc9a2ee, 0x6fcbc2, 0xc6c7cc,
                                  0x898a92, 0xff9b95, 0xb8de8a, 0xf5cf7c, 0x9ccbff, 0xdec3ff, 0x9ce6dd, 0xf4f4f6};
// Deeper than the letters, so that white words can stand on them.
constexpr Sixteen kDarkBehind = {0x29292c, 0xa8362f, 0x47742a, 0x856114, 0x1f66ab, 0x7a4ba3, 0x1c7370, 0xb9bac0,
                                 0x4a4b52, 0xc4453d, 0x5a8f36, 0xa57a1c, 0x2f7cc9, 0x9360bf, 0x258a86, 0xe8e8ea};
constexpr Sixteen kLightLetters = {0x1d1d20, 0xc4302b, 0x3d681b, 0x8a6100, 0x0b5cab, 0x8036a3, 0x0b6a6e, 0x5b5c63,
                                   0x6b6c74, 0xb3261e, 0x2f7d32, 0x7a5200, 0x0a66ba, 0x9333b8, 0x08787d, 0x1d1d20};
constexpr Sixteen kLightBehind = {0x3b3b40, 0xf6c3bf, 0xcbe6b5, 0xf4dfa6, 0xbcdcf8, 0xe4cdf3, 0xb9e4e2, 0xe0e0e3,
                                  0xb9bac0, 0xf0a7a1, 0xb2d794, 0xecce7c, 0x9ccaf3, 0xd5b2ea, 0x98d6d3, 0xf0f0f2};

Color from(const Sixteen& colours, int number) { return bamboo::rgb(colours[static_cast<std::size_t>(std::clamp(number, 0, 15))]); }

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

Color terminal_letters(int number) { return from(shade() == Shade::dark ? kDarkLetters : kLightLetters, number); }
Color terminal_behind(int number) { return from(shade() == Shade::dark ? kDarkBehind : kLightBehind, number); }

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
