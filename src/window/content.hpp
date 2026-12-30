// What is in a file, read to be shown.
#pragma once

#include "text/encoding.hpp"

#include <cstdint>
#include <string>
#include <variant>

namespace guoi::window {

struct TextContent {
    text::Loaded loaded;
    std::uint64_t stamp = 0;
};
struct PictureContent {
    std::uintmax_t size = 0; // of the file
    int width = 0;           // in pixels
    int height = 0;
    std::uint64_t stamp = 0;
};
// Not a text and not a picture.
struct OtherContent {
    std::string kind; // "PDF document"
    std::uintmax_t size = 0;
};
// Nobody read it yet: opening it would take a while.
struct BigContent {
    std::uintmax_t size = 0;
};
struct NoContent {
    std::string reason;
    bool free = false; // nothing has this name yet, and the folder for it is there
};
using Content = std::variant<TextContent, PictureContent, OtherContent, BigContent, NoContent>;

inline constexpr std::uintmax_t kAskFrom = 50ull << 20;

// Blocks: only from a helper thread. A file over `largest` is not read.
[[nodiscard]] Content read_content(const std::string& path, std::uintmax_t largest = kAskFrom);

// "2.3 MB"
[[nodiscard]] std::string shown_size(std::uintmax_t bytes);

} // namespace guoi::window
