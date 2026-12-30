// Pictures of a stranger's project, read by the reader inside bamboui. Guoi lets
// it have a file only when somebody opens a picture. That reader had mistakes
// that ended the app or filled the memory: these examples keep their repairs
// (patches/bamboui/0036) from getting lost with a newer version of it.
#include "support/bad_bytes.hpp"
#include "window/picture_size.hpp"
#include "window/temporary_folder.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

// Inside libbamboo.so, which has no header for them.
extern "C" {
unsigned char* stbi_load_from_memory(const unsigned char* bytes, int length, int* width, int* height, int* channels, int wanted);
unsigned char* stbi_load_gif_from_memory(const unsigned char* bytes, int length, int** delays, int* width, int* height, int* frames, int* channels, int wanted);
const char* stbi_failure_reason();
void stbi_image_free(void* pixels);
}

namespace {

// Numbers of two bytes. GIF has the small one first, PNG and JPEG the big one.
std::string small_first(int value) { return {static_cast<char>(value & 0xff), static_cast<char>(value >> 8)}; }
std::string big_first(int value) { return {static_cast<char>(value >> 8), static_cast<char>(value & 0xff)}; }

using Pixels = std::unique_ptr<unsigned char, void (*)(void*)>;

// Why a picture could not be read. Empty: it could.
std::string trouble_with(const std::string& bytes) {
    int width = 0, height = 0, channels = 0;
    const auto* const start = reinterpret_cast<const unsigned char*>(bytes.data());
    const Pixels pixels(stbi_load_from_memory(start, static_cast<int>(bytes.size()), &width, &height, &channels, 4), stbi_image_free);
    return pixels ? "" : stbi_failure_reason();
}

// One white point on nothing, further to the right in each frame. 0x0c in front
// of a frame: go back to the one before it afterwards. As big as a real picture,
// because a small one hides the mistake: it read wrong memory, but no forbidden one.
constexpr int kWide = 800, kHigh = 600;
std::string jumping_point(int frames, int wide = kWide, int high = kHigh) {
    std::string out = "GIF89a" + small_first(wide) + small_first(high) + std::string("\x80\0\0\0\0\0\xff\xff\xff", 9);
    for (int i = 0; i < frames; ++i) {
        out += std::string("!\xf9\4\x0c\5\0\0\0", 8);
        out += "," + small_first(i) + small_first(0) + small_first(1) + small_first(1) + std::string("\0\2\2L\1\0", 6);
    }
    return out + ";";
}

// Where something can be seen in one frame, as numbers of points from the left upper corner.
std::vector<int> visible_points(const unsigned char* frame) {
    std::vector<int> out;
    for (int i = 0; i < kWide * kHigh; ++i) {
        if (frame[i * 4 + 3] != 0) out.push_back(i);
    }
    return out;
}

// Zeros, packed as tight as a PNG allows: 258 of them in 13 bits.
std::string packed_zeros(int times) {
    std::string bits = "110" "00110000"; // the only block, with the usual codes; one zero
    for (int i = 0; i < times; ++i) bits += "11000101" "00000"; // 258 times what was one step before
    bits += "0000000"; // the end of the block
    std::string out = "\x78\x01";
    for (std::size_t at = 0; at < bits.size(); at += 8) {
        int byte = 0;
        for (std::size_t bit = 0; bit < 8 && at + bit < bits.size(); ++bit) byte |= (bits[at + bit] - '0') << bit;
        out += static_cast<char>(byte);
    }
    return out;
}

// One part of a PNG. The reader does not look at the check sum at its end.
std::string part(const std::string& name, const std::string& bytes) {
    const auto length = static_cast<int>(bytes.size());
    return big_first(length >> 16) + big_first(length & 0xffff) + name + bytes + std::string(4, '\0');
}

std::string one_point_png(const std::string& packed) {
    const std::string size = big_first(0) + big_first(1) + big_first(0) + big_first(1);
    return "\x89PNG\r\n\x1a\n" + part("IHDR", size + std::string("\x08\x06\0\0\0", 5)) + part("IDAT", packed) + part("IEND", "");
}

// 8 x 8 grey points, sent in so many passes, each one bit finer than the one before.
std::string jpeg_in_passes(int passes) {
    const auto block = [](char kind, const std::string& bytes) { return std::string("\xff") + kind + big_first(static_cast<int>(bytes.size()) + 2) + bytes; };
    std::string out = "\xff\xd8" + block('\xdb', std::string(1, '\0') + std::string(64, '\1'));
    out += block('\xc2', "\x08" + big_first(8) + big_first(8) + std::string("\1\1\x11\0", 4));
    out += block('\xc4', std::string("\0\1", 2) + std::string(16, '\0'));
    out += block('\xda', std::string("\1\1\0\0\0\1", 6));
    for (int i = 1; i < passes; ++i) out += block('\xda', std::string("\1\1\0\0\0\x10", 6));
    return out + "\xff\xd9";
}

// How many points the reader made of a file, over all its frames. 0: it is no picture.
std::uint64_t points_of(std::string_view bytes) {
    int width = 0, height = 0, frames = 1, channels = 0;
    int* delays = nullptr;
    const auto* const start = reinterpret_cast<const unsigned char*>(bytes.data());
    const int length = static_cast<int>(bytes.size());
    const Pixels pixels(bytes.starts_with("GIF8") ? stbi_load_gif_from_memory(start, length, &delays, &width, &height, &frames, &channels, 4)
                                                  : stbi_load_from_memory(start, length, &width, &height, &channels, 4),
                        stbi_image_free);
    stbi_image_free(delays);
    return pixels ? static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(height) * static_cast<std::uint64_t>(frames) : 0;
}

} // namespace

TEST_CASE("a picture that moves and goes back to the frame before can be read") {
    const std::string bytes = jumping_point(6);
    int width = 0, height = 0, frames = 0, channels = 0;
    int* delays = nullptr;
    const auto* const start = reinterpret_cast<const unsigned char*>(bytes.data());
    const Pixels pixels(stbi_load_gif_from_memory(start, static_cast<int>(bytes.size()), &delays, &width, &height, &frames, &channels, 4), stbi_image_free);
    stbi_image_free(delays);
    REQUIRE(pixels);
    REQUIRE(frames == 6);
    for (int i = 0; i < frames; ++i) CHECK(visible_points(pixels.get() + i * kWide * kHigh * 4) == std::vector<int>{i});
}

TEST_CASE("a PNG unpacks to what its size needs, not to far more") {
    CHECK(trouble_with(one_point_png(packed_zeros(1))).empty()); // a bit too much is common
    CHECK(trouble_with(one_point_png(packed_zeros(400))) == "too much data");
}

TEST_CASE("a JPEG cannot keep a processor busy with thousands of passes") {
    CHECK(trouble_with(jpeg_in_passes(20)).empty());
    CHECK(trouble_with(jpeg_in_passes(1001)) == "too many scans");
}

TEST_CASE("a spoiled picture is never bigger than it was measured before") {
    const guoi::test::TemporaryFolder folder;
    const guoi::test::BadBytes from{.examples = {jumping_point(3, 9, 7), one_point_png(packed_zeros(1)), jpeg_in_passes(3)},
                                    .pieces = {std::string("!\xf9\4\x0c\5\0\0\0", 8), "!\xf9\5", "!\xfe", "!", ",", ";", std::string(1, '\0'), "IDAT", "IHDR", "\xff\xda", "\xff\xc4"},
                                    .rounds = 1500};
    guoi::test::with_bad_bytes(from, [&folder](std::string_view bytes, guoi::test::Chance&) {
        const auto measured = guoi::window::picture_size(folder.write("picture", bytes), bytes).pixels;
        // Guoi says "too big" about bigger ones and leaves them alone. Its limit is higher, but this test has no time.
        if (measured > 1'000'000) return;
        CHECK(points_of(bytes) <= measured);
    });
}
