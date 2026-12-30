#include "window/picture_size.hpp"

#include <bamboo/core/window_extras.hpp>

#include <algorithm>
#include <cstddef>

namespace guoi::window {

namespace {

// All frames of a GIF are unpacked at once, and a small file can have thousands
// of them. This only walks over its blocks. A file that is cut off ends the walk.
int frames_of_gif(std::string_view bytes) {
    constexpr int kFrame = 0x2c;
    constexpr int kExtra = 0x21;
    constexpr int kTime = 0xf9;
    const auto at = [bytes](std::size_t place) -> unsigned { return place < bytes.size() ? static_cast<unsigned char>(bytes[place]) : 0; };
    // The size of a table of colours, three bytes each, when the flags say there is one.
    const auto colours = [](unsigned flags) -> std::size_t { return (flags & 0x80u) != 0 ? std::size_t{3} << ((flags & 7u) + 1) : 0; };
    std::size_t place = 13 + colours(at(10));
    int frames = 0;
    while (at(place) == kFrame || at(place) == kExtra) {
        // How long a frame stays is always 4 bytes. After a longer or shorter one bamboui
        // goes on at once, so does this: frames behind it would be unpacked and not counted.
        if (at(place) == kExtra && at(place + 1) == kTime && at(place + 2) != 4) {
            place += 3 + at(place + 2);
            continue;
        }
        const bool frame = at(place) == kFrame;
        frames += frame ? 1 : 0;
        place += frame ? 11 + colours(at(place + 9)) : 2;
        // Then pieces with their length in front, up to an empty one.
        while (at(place) != 0) place += at(place) + 1;
        ++place;
    }
    return std::max(frames, 1);
}

} // namespace

PictureSize picture_size(const std::string& path, std::string_view bytes) {
    const bamboo::ImageSize size = bamboo::image_size(path);
    if (size.width <= 0 || size.height <= 0) return {};
    const int frames = bytes.starts_with("GIF8") ? frames_of_gif(bytes) : 1;
    return {size.width, size.height, static_cast<std::uint64_t>(size.width) * static_cast<std::uint64_t>(size.height) * static_cast<std::uint64_t>(frames)};
}

} // namespace guoi::window
