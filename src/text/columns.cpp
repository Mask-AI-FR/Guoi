#include "text/columns.hpp"

#include <bamboo/components/text/TextApi.hpp>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>

namespace guoi::text {

namespace {

struct Range {
    char32_t first, last;
};

// Signs without a shape that no writing needs. A stranger can hide with them what a
// line does ("Trojan Source"): some turn the rest of it around, so that code
// looks like a comment, and the others can spell a whole program nobody sees.
// Not in here, because people do write with them: U+200C and U+200D, which part
// or join letters and emoji, and U+FE0E and U+FE0F, which choose how an emoji looks.
constexpr std::array<Range, 18> kHiding{{{0xAD, 0xAD}, {0x34F, 0x34F}, {0x61C, 0x61C}, {0x115F, 0x1160}, {0x17B4, 0x17B5},
    {0x180E, 0x180E}, {0x200B, 0x200B}, {0x200E, 0x200F}, {0x2028, 0x202E}, {0x2060, 0x206F}, {0x3164, 0x3164}, {0xFE00, 0xFE0D},
    {0xFEFF, 0xFEFF}, {0xFFA0, 0xFFA0}, {0xFFF0, 0xFFFB}, {0x1BCA0, 0x1BCA3}, {0x1D173, 0x1D17A}, {0xE0000, 0xE0FFF}}};

// Asking for the width of a sign is slow, and a file uses the same ones again
// and again. 0 = not asked yet, otherwise the width plus one.
int columns_of(char32_t codepoint) {
    static std::array<std::atomic<std::int8_t>, 0x10000> known;
    if (codepoint >= 0x20 && codepoint < 0x7F) return 1; // nearly all code
    if (is_control(codepoint)) return 1;
    if (codepoint >= known.size()) return bamboo::txt::api::cell_columns(codepoint);
    std::atomic<std::int8_t>& slot = known[codepoint];
    if (const int width = slot.load(std::memory_order_relaxed); width > 0) return width - 1;
    const int width = bamboo::txt::api::cell_columns(codepoint);
    slot.store(static_cast<std::int8_t>(width + 1), std::memory_order_relaxed);
    return width;
}

// U+FE0F asks for the coloured, wide form of the sign before it.
constexpr std::string_view kEmojiSign = "\xEF\xB8\x8F";

bool joins_character_before(char32_t codepoint) {
    return codepoint >= 0x300 && !is_control(codepoint) && columns_of(codepoint) == 0;
}

// Some bytes only look like a sign: they are more than it needs, half of a pair
// of UTF-16, or a number past the last sign there is.
bool is_sign(char32_t codepoint, int bytes) {
    constexpr std::array<char32_t, 5> kSmallest = {0, 0, 0x80, 0x800, 0x10000}; // for each count of bytes
    const bool half_pair = codepoint >= 0xD800 && codepoint < 0xE000;
    return codepoint >= kSmallest[static_cast<std::size_t>(bytes)] && codepoint <= 0x10FFFF && !half_pair;
}

} // namespace

Decoded decode(std::string_view bytes, std::size_t at) {
    if (at >= bytes.size()) return {};
    const auto byte = [&](std::size_t i) -> unsigned { return static_cast<unsigned char>(bytes[at + i]); };
    const unsigned first = byte(0);
    if (first < 0x80) return {first, 1};
    const int length = first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : 2;
    if (first < 0xC2 || first > 0xF4 || at + static_cast<std::size_t>(length) > bytes.size()) return {0xFFFD, 1};
    char32_t codepoint = first & (0xFFu >> (length + 1));
    for (int i = 1; i < length; ++i) {
        const unsigned next = byte(static_cast<std::size_t>(i));
        if ((next & 0xC0) != 0x80) return {0xFFFD, 1};
        codepoint = (codepoint << 6) | (next & 0x3F);
    }
    return is_sign(codepoint, length) ? Decoded{codepoint, length} : Decoded{0xFFFD, 1};
}

std::string encode(char32_t codepoint) {
    std::string out;
    const auto put = [&out](unsigned value) { out.push_back(static_cast<char>(value)); };
    if (codepoint > 0x10FFFF || (codepoint >= 0xD800 && codepoint < 0xE000)) codepoint = 0xFFFD;
    if (codepoint < 0x80) {
        put(codepoint);
    } else if (codepoint < 0x800) {
        put(0xC0 | (codepoint >> 6));
        put(0x80 | (codepoint & 0x3F));
    } else if (codepoint < 0x10000) {
        put(0xE0 | (codepoint >> 12));
        put(0x80 | ((codepoint >> 6) & 0x3F));
        put(0x80 | (codepoint & 0x3F));
    } else {
        put(0xF0 | (codepoint >> 18));
        put(0x80 | ((codepoint >> 12) & 0x3F));
        put(0x80 | ((codepoint >> 6) & 0x3F));
        put(0x80 | (codepoint & 0x3F));
    }
    return out;
}

bool is_control(char32_t codepoint) {
    if (codepoint == U'\t') return false;
    if (codepoint < 0x20 || (codepoint >= 0x7F && codepoint < 0xA0)) return true;
    const auto range = std::ranges::find_if(kHiding, [codepoint](const Range& one) { return codepoint <= one.last; });
    return range != kHiding.end() && codepoint >= range->first;
}

std::string picture_of(char32_t control) {
    if (control < 0x20) return encode(0x2400 + control);
    return encode(control == 0x7F ? U'\u2421' : U'\uFFFD');
}

std::string all_seen(std::string_view words) {
    std::string out;
    out.reserve(words.size());
    for (std::size_t at = 0; at < words.size();) {
        const Decoded next = decode(words, at);
        const bool hides = is_control(next.codepoint) && next.codepoint != U'\n';
        out += hides ? picture_of(next.codepoint) : encode(next.codepoint);
        at += static_cast<std::size_t>(next.bytes);
    }
    return out;
}

int next_character(std::string_view line, int column) {
    std::size_t at = static_cast<std::size_t>(std::max(column, 0));
    at += static_cast<std::size_t>(decode(line, at).bytes);
    for (Decoded mark = decode(line, at); mark.bytes > 0 && joins_character_before(mark.codepoint); mark = decode(line, at)) {
        at += static_cast<std::size_t>(mark.bytes);
    }
    return static_cast<int>(std::min(at, line.size()));
}

int previous_character(std::string_view line, int column) {
    int at = std::min(column, static_cast<int>(line.size()));
    while (at > 0) {
        --at;
        while (at > 0 && (static_cast<unsigned char>(line[static_cast<std::size_t>(at)]) & 0xC0) == 0x80) --at;
        if (!joins_character_before(decode(line, static_cast<std::size_t>(at)).codepoint)) break;
    }
    return std::max(at, 0);
}

Shown shown_at(std::string_view line, int column, int cell, int tab_size) {
    const std::size_t at = static_cast<std::size_t>(std::max(column, 0));
    const Decoded first = decode(line, at);
    if (first.bytes == 0) return {static_cast<int>(line.size()), 0};
    if (first.codepoint == U'\t') return {column + 1, tab_size - cell % tab_size};
    Shown out{column + first.bytes, columns_of(first.codepoint)};
    if (static_cast<std::size_t>(out.next) >= line.size() || static_cast<unsigned char>(line[static_cast<std::size_t>(out.next)]) < 0x80) return out;
    out.next = next_character(line, column);
    const std::string_view marks = line.substr(at + static_cast<std::size_t>(first.bytes), static_cast<std::size_t>(out.next - column - first.bytes));
    if (out.cells == 1 && marks.find(kEmojiSign) != std::string_view::npos) out.cells = 2;
    return out;
}

int utf16_of_byte(std::string_view line, int column) {
    int units = 0;
    std::size_t at = 0;
    const std::size_t end = std::min(static_cast<std::size_t>(std::max(column, 0)), line.size());
    while (at < end) {
        const Decoded next = decode(line, at);
        units += next.codepoint >= 0x10000 ? 2 : 1;
        at += static_cast<std::size_t>(next.bytes);
    }
    return units;
}

int byte_of_utf16(std::string_view line, int units) {
    std::size_t at = 0;
    while (units > 0 && at < line.size()) {
        const Decoded next = decode(line, at);
        units -= next.codepoint >= 0x10000 ? 2 : 1;
        at += static_cast<std::size_t>(next.bytes);
    }
    return static_cast<int>(at);
}

int cell_of_byte(std::string_view line, int column, int tab_size) {
    int cell = 0;
    int at = 0;
    const int end = std::min(column, static_cast<int>(line.size()));
    while (at < end) {
        const Shown next = shown_at(line, at, cell, tab_size);
        if (next.next > end) break; // between a letter and its accent
        cell += next.cells;
        at = next.next;
    }
    return cell;
}

int byte_of_cell(std::string_view line, float cell, int tab_size, bool nearest) {
    int column = 0;
    int start = 0;
    const int end = static_cast<int>(line.size());
    while (column < end) {
        const Shown next = shown_at(line, column, start, tab_size);
        const int stop = start + next.cells;
        const float edge = nearest ? static_cast<float>(start + stop) / 2.0f : static_cast<float>(stop);
        if (cell < edge) return column;
        column = next.next;
        start = stop;
    }
    return end;
}

} // namespace guoi::text
