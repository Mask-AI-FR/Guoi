// How big a picture is, before anybody unpacks it.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace guoi::window {

struct PictureSize {
    int width = 0; // 0: this is no picture
    int height = 0;
    std::uint64_t pixels = 0; // of all its frames, when it moves
};
// Reads the beginning of the file again; `bytes` is all that is in it. Any thread.
[[nodiscard]] PictureSize picture_size(const std::string& path, std::string_view bytes);

} // namespace guoi::window
