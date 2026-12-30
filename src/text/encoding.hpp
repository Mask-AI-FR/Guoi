// Files come in several encodings; inside the app text is always UTF-8 with
// '\n'. What a file used is remembered, and saving gives the same bytes back.
#pragma once

#include "text/text.hpp"

#include <cstddef>
#include <string>
#include <string_view>

namespace guoi::text {

enum class Encoding { utf8, utf8_bom, utf16_le, utf16_be, windows_1252 };
enum class LineEnding { lf, crlf };

struct Format {
    Encoding encoding = Encoding::utf8;
    LineEnding line_ending = LineEnding::lf;
};

struct Loaded {
    Text text;
    Format format;
    // Pictures, programs and other files that are not text. `text` is empty.
    bool binary = false;
};

[[nodiscard]] Loaded from_bytes(std::string_view bytes);
// So much of the start is enough to know most files that are not text.
inline constexpr std::size_t kStartOfFile = 8192;
// Whether the start of a file says so already. When not, only all of it can tell.
[[nodiscard]] bool surely_binary(std::string_view start);
// `lost` tells how many characters the encoding could not hold (they become '?').
[[nodiscard]] std::string to_bytes(const Text& text, Format format, int* lost = nullptr);

[[nodiscard]] bool valid_utf8(std::string_view bytes);
// Words of another program, such as the clipboard or a language server, the
// way a text takes them: valid UTF-8, with '\n' between lines.
[[nodiscard]] std::string cleaned(std::string_view bytes);
[[nodiscard]] std::string_view name_of(Encoding encoding);

} // namespace guoi::text
