#include "text/encoding.hpp"

#include "text/columns.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace guoi::text {

namespace {

constexpr std::string_view kBom = "\xEF\xBB\xBF";

// What Windows-1252 has where Latin-1 has control characters. The five empty
// places keep their own number, so every byte survives a round trip.
constexpr std::array<char32_t, 32> kWindows = {
    0x20AC, 0x81,   0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160,
    0x2039, 0x0152, 0x8D,   0x017D, 0x8F,   0x90,   0x2018, 0x2019, 0x201C, 0x201D, 0x2022,
    0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x9D,   0x017E, 0x0178};

std::string from_windows(std::string_view bytes) {
    std::string out;
    out.reserve(bytes.size() + bytes.size() / 8);
    for (const char c : bytes) {
        const auto byte = static_cast<unsigned char>(c);
        if (byte < 0x80) out.push_back(c);
        else out += encode(byte < 0xA0 ? kWindows[byte - 0x80] : byte);
    }
    return out;
}

std::string from_utf16(std::string_view bytes, bool big) {
    std::string out;
    out.reserve(bytes.size());
    const auto unit = [&](std::size_t i) -> char32_t {
        const auto first = static_cast<unsigned char>(bytes[i]);
        const auto second = static_cast<unsigned char>(bytes[i + 1]);
        return big ? static_cast<char32_t>(first << 8 | second) : static_cast<char32_t>(second << 8 | first);
    };
    for (std::size_t i = 0; i + 1 < bytes.size(); i += 2) {
        char32_t codepoint = unit(i);
        if (codepoint >= 0xD800 && codepoint < 0xDC00 && i + 3 < bytes.size()) {
            const char32_t low = unit(i + 2);
            if (low >= 0xDC00 && low < 0xE000) {
                codepoint = 0x10000 + ((codepoint - 0xD800) << 10) + (low - 0xDC00);
                i += 2;
            }
        }
        out += encode(codepoint);
    }
    return out;
}

// Only when every line ends the Windows way. A file with both kinds keeps its
// '\r' in the text, so saving never rewrites lines nobody touched.
bool uses_crlf(std::string_view bytes) {
    std::size_t breaks = 0;
    for (std::size_t at = bytes.find('\n'); at != std::string_view::npos; at = bytes.find('\n', at + 1)) {
        if (at == 0 || bytes[at - 1] != '\r') return false;
        ++breaks;
    }
    return breaks > 0;
}

Loaded finish(std::string_view utf8, Encoding encoding) {
    Loaded out;
    out.format.encoding = encoding;
    if (!uses_crlf(utf8)) {
        out.text = Text(utf8);
        return out;
    }
    out.format.line_ending = LineEnding::crlf;
    std::string plain;
    plain.reserve(utf8.size());
    for (std::size_t i = 0; i < utf8.size(); ++i) {
        if (utf8[i] == '\r' && i + 1 < utf8.size() && utf8[i + 1] == '\n') continue;
        plain.push_back(utf8[i]);
    }
    out.text = Text(plain);
    return out;
}

void put_unit(std::string& out, char32_t unit, bool big) {
    const char high = static_cast<char>(unit >> 8 & 0xFF);
    const char low = static_cast<char>(unit & 0xFF);
    out.push_back(big ? high : low);
    out.push_back(big ? low : high);
}

std::string to_utf16(std::string_view utf8, bool big) {
    std::string out;
    out.reserve(utf8.size() * 2 + 2);
    put_unit(out, 0xFEFF, big);
    for (std::size_t at = 0; at < utf8.size();) {
        const Decoded next = decode(utf8, at);
        at += static_cast<std::size_t>(next.bytes);
        if (next.codepoint < 0x10000) {
            put_unit(out, next.codepoint, big);
        } else {
            put_unit(out, 0xD800 + ((next.codepoint - 0x10000) >> 10), big);
            put_unit(out, 0xDC00 + ((next.codepoint - 0x10000) & 0x3FF), big);
        }
    }
    return out;
}

std::string to_windows(std::string_view utf8, int& lost) {
    std::string out;
    out.reserve(utf8.size());
    for (std::size_t at = 0; at < utf8.size();) {
        const Decoded next = decode(utf8, at);
        at += static_cast<std::size_t>(next.bytes);
        const auto special = std::find(kWindows.begin(), kWindows.end(), next.codepoint);
        if (special != kWindows.end()) {
            out.push_back(static_cast<char>(0x80 + (special - kWindows.begin())));
        } else if (next.codepoint < 0x80 || (next.codepoint >= 0xA0 && next.codepoint < 0x100)) {
            out.push_back(static_cast<char>(next.codepoint));
        } else {
            out.push_back('?');
            ++lost;
        }
    }
    return out;
}

// Fails closed: a broken UTF-16 file opens as "not text". Showing it with
// replacement signs would destroy those places on the next save.
Loaded load_utf16(std::string_view bytes) {
    const bool big = bytes[0] == '\xFE';
    const std::string utf8 = from_utf16(bytes.substr(2), big);
    if (to_utf16(utf8, big) == bytes) return finish(utf8, big ? Encoding::utf16_be : Encoding::utf16_le);
    Loaded out;
    out.binary = true;
    return out;
}

} // namespace

bool valid_utf8(std::string_view bytes) {
    for (std::size_t at = 0; at < bytes.size();) {
        if (static_cast<unsigned char>(bytes[at]) < 0x80) {
            ++at;
            continue;
        }
        const Decoded next = decode(bytes, at);
        const bool wrong_length = (next.bytes == 3 && next.codepoint < 0x800) || (next.bytes == 4 && next.codepoint < 0x10000);
        const bool half_pair = next.codepoint >= 0xD800 && next.codepoint < 0xE000;
        if (next.bytes == 1 || wrong_length || half_pair || next.codepoint > 0x10FFFF) return false;
        at += static_cast<std::size_t>(next.bytes);
    }
    return true;
}

bool surely_binary(std::string_view start) {
    // UTF-16 is full of zeros, and a start may end in the middle of a letter.
    const bool marked = start.starts_with(kBom) || start.starts_with("\xFF\xFE") || start.starts_with("\xFE\xFF");
    return !marked && start.substr(0, kStartOfFile).find('\0') != std::string_view::npos;
}

Loaded from_bytes(std::string_view bytes) {
    if (bytes.starts_with(kBom) && valid_utf8(bytes)) return finish(bytes.substr(kBom.size()), Encoding::utf8_bom);
    if (bytes.starts_with("\xFF\xFE") || bytes.starts_with("\xFE\xFF")) return load_utf16(bytes);
    if (bytes.substr(0, kStartOfFile).find('\0') != std::string_view::npos) {
        Loaded out;
        out.binary = true;
        return out;
    }
    if (valid_utf8(bytes)) return finish(bytes, Encoding::utf8);
    return finish(from_windows(bytes), Encoding::windows_1252);
}

std::string to_bytes(const Text& text, Format format, int* lost) {
    std::string utf8 = text.str();
    if (format.line_ending == LineEnding::crlf) {
        std::string wide;
        wide.reserve(utf8.size() + static_cast<std::size_t>(text.line_count()));
        for (const char c : utf8) {
            if (c == '\n') wide.push_back('\r');
            wide.push_back(c);
        }
        utf8 = std::move(wide);
    }
    int missing = 0;
    switch (format.encoding) {
    case Encoding::utf8: break;
    case Encoding::utf8_bom: utf8.insert(0, kBom); break;
    case Encoding::utf16_le: utf8 = to_utf16(utf8, false); break;
    case Encoding::utf16_be: utf8 = to_utf16(utf8, true); break;
    case Encoding::windows_1252: utf8 = to_windows(utf8, missing); break;
    }
    if (lost) *lost = missing;
    return utf8;
}

std::string cleaned(std::string_view bytes) {
    std::string out;
    out.reserve(bytes.size());
    const bool valid = valid_utf8(bytes);
    for (std::size_t at = 0; at < bytes.size();) {
        if (bytes[at] == '\r') {
            if (at + 1 >= bytes.size() || bytes[at + 1] != '\n') out += '\n';
            ++at;
            continue;
        }
        const Decoded next = valid ? Decoded{0, 1} : decode(bytes, at);
        if (valid) out += bytes[at];
        else out += encode(next.codepoint);
        at += static_cast<std::size_t>(next.bytes);
    }
    return out;
}

std::string_view name_of(Encoding encoding) {
    switch (encoding) {
    case Encoding::utf8: return "UTF-8";
    case Encoding::utf8_bom: return "UTF-8 with BOM";
    case Encoding::utf16_le: return "UTF-16 LE";
    case Encoding::utf16_be: return "UTF-16 BE";
    case Encoding::windows_1252: return "Windows-1252";
    }
    return "UTF-8";
}

} // namespace guoi::text
