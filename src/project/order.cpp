#include "project/order.hpp"

#include "text/columns.hpp"

#include <cstddef>

namespace guoi::project {

namespace {

// The letters from U+00C0 and from U+0100 on, 0x40 and 0x80 of them.
constexpr std::string_view kLatin1 = "aaaaaaaceeeeiiiidnooooo*ouuuuypsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
constexpr std::string_view kLatinA =
    "aaaaaaccccccccddddeeeeeeeeeegggggggghhhhiiiiiiiiiiiijjkkklllllllllln"
    "nnnnnnnnoooooooorrrrrrssssssssttttttuuuuuuuuuuuuwwyyyzzzzzzs";
static_assert(kLatin1.size() == 0x40 && kLatinA.size() == 0x80);

bool is_digit(char32_t c) { return c >= '0' && c <= '9'; }

// Walks through a name one folded letter at a time.
struct Walk {
    std::string_view text;
    std::size_t at = 0;

    char32_t next() {
        while (at < text.size()) {
            const text::Decoded one = text::decode(text, at);
            at += static_cast<std::size_t>(one.bytes);
            if (const char32_t letter = fold(one.codepoint)) return letter;
        }
        return 0;
    }

    // The digits from the current place on, without zeros in front.
    std::string_view number() {
        while (at < text.size() && text[at] == '0') ++at;
        const std::size_t start = at;
        while (at < text.size() && is_digit(static_cast<unsigned char>(text[at]))) ++at;
        return text.substr(start, at - start);
    }
};

} // namespace

// Long because each group of letters has its line here, and nothing else.
char32_t fold(char32_t c) {
    if (c < 0x80) return c >= 'A' && c <= 'Z' ? c + 0x20 : c;
    if (c < 0xC0 || c == 0xD7 || c == 0xF7) return c; // the last two are signs, not letters
    if (c < 0x100) return static_cast<unsigned char>(kLatin1[c - 0xC0]);
    if (c < 0x180) return static_cast<unsigned char>(kLatinA[c - 0x100]);
    if (c >= 0x300 && c < 0x370) return 0;
    if ((c >= 0x391 && c <= 0x3A9) || (c >= 0x410 && c <= 0x42F)) return c + 0x20;
    if (c >= 0x400 && c <= 0x40F) return c + 0x50;
    return c;
}

bool comes_before(std::string_view a, std::string_view b) {
    Walk left{a}, right{b};
    while (true) {
        const char32_t x = left.next(), y = right.next();
        if (is_digit(x) && is_digit(y)) {
            // Back to the digit itself, which is one byte. Not to where the step
            // began: a loose accent may stand before the digit.
            --left.at;
            --right.at;
            const std::string_view first = left.number(), second = right.number();
            if (first.size() != second.size()) return first.size() < second.size();
            if (first != second) return first < second;
            continue;
        }
        if (x != y) return x < y;
        if (x == 0) return a < b; // the same to the eye; keep a fixed order
    }
}

} // namespace guoi::project
