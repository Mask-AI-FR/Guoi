#include "window/content.hpp"

#include "platform/files.hpp"
#include "window/picture_size.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <string_view>
#include <system_error>
#include <utility>

namespace guoi::window {

namespace {

using std::string_view_literals::operator""sv;

constexpr std::string_view kNotShown = "Picture of a kind Guoi cannot show";

bool is_webp(std::string_view bytes) {
    return bytes.starts_with("RIFF") && bytes.substr(0, 12).ends_with("WEBP");
}

// By the first bytes, because a name can be wrong.
bool is_picture(std::string_view bytes) {
    constexpr std::array kStarts = {"\x89PNG\r\n\x1a\n"sv, "\xff\xd8\xff"sv, "GIF87a"sv, "GIF89a"sv, "BM"sv};
    if (std::ranges::any_of(kStarts, [bytes](std::string_view start) { return bytes.starts_with(start); })) return true;
    return is_webp(bytes);
}

// Four bytes for each pixel, twice while it is being unpacked: half a gigabyte.
// The photos of today's phones are below this.
constexpr std::uint64_t kMostPixels = 64'000'000;

Content picture_in(const std::string& path, const std::string& bytes, std::uint64_t stamp) {
    const PictureSize found = picture_size(path, bytes);
    if (found.width <= 0 || found.height <= 0) {
        // bamboui reads WebP only when the library for it was there as it was built. It is not in the finished Guoi.
        return OtherContent{std::string(is_webp(bytes) ? kNotShown : "Damaged picture"), bytes.size()};
    }
    // Closed: the memory it needs could end the program, with everybody's typed words.
    if (found.pixels > kMostPixels) return OtherContent{"Picture too big to show here", bytes.size()};
    return PictureContent{bytes.size(), found.width, found.height, stamp};
}

struct KnownKind {
    std::string_view endings;
    std::string_view words;
};
constexpr std::array<KnownKind, 11> kKinds = {{
    {".pdf ", "PDF document"},
    {".zip .tar .gz .tgz .xz .zst .bz2 .7z .rar .jar .whl .deb .rpm .apk ", "Archive"},
    {".mp3 .wav .ogg .flac .m4a .opus ", "Sound"},
    {".mp4 .mov .mkv .webm .avi ", "Video"},
    {".ttf .otf .woff .woff2 ", "Font"},
    {".db .sqlite .sqlite3 ", "Database"},
    {".doc .docx .odt .xls .xlsx .ods .ppt .pptx .odp ", "Office document"},
    {".ico .tif .tiff .avif .heic .psd ", kNotShown},
    {".so .a .o .dll .exe .bin .wasm .dylib ", "Program or library"},
    {".pyc .class ", "Compiled code"},
    {".pt .onnx .safetensors .gguf .npy .npz .parquet ", "Data"},
}};

std::string kind_of(const std::string& path, std::string_view bytes) {
    std::string ending = std::filesystem::path(path).extension().string();
    std::ranges::transform(ending, ending.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (!ending.empty()) {
        for (const KnownKind& kind : kKinds) {
            if (kind.endings.find(ending + " ") != std::string_view::npos) return std::string(kind.words);
        }
    }
    return bytes.starts_with("\x7f"
                             "ELF")
               ? "Program or library"
               : "Not a text file";
}

} // namespace

Content read_content(const std::string& path, std::uintmax_t largest) {
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    // One that nobody can open is no question: read_file() has the words for it.
    if (!error && size > largest && size <= platform::kLargestFile) return BigContent{size};
    // The stamp comes first: should somebody write the file while it is being
    // read, the next look at the disk finds another stamp and reads again.
    const std::uint64_t stamp = platform::stamp(path);
    const platform::Result<std::string> bytes = platform::read_file(path);
    if (!bytes) {
        const bool nothing_there = error == std::errc::no_such_file_or_directory;
        return NoContent{bytes.reason(), nothing_there && std::filesystem::is_directory(std::filesystem::path(path).parent_path(), error)};
    }
    if (is_picture(*bytes)) return picture_in(path, *bytes, stamp);
    text::Loaded loaded = text::from_bytes(*bytes);
    if (loaded.binary) return OtherContent{kind_of(path, *bytes), bytes->size()};
    return TextContent{std::move(loaded), stamp};
}

std::string shown_size(std::uintmax_t bytes) {
    constexpr std::array kUnits = {"bytes", "KB", "MB", "GB"};
    double size = static_cast<double>(bytes);
    std::size_t unit = 0;
    while (size >= 1000 && unit + 1 < kUnits.size()) {
        size /= 1000;
        ++unit;
    }
    std::array<char, 32> out{};
    // 9.4 MB, but 94 MB and 940 bytes.
    std::snprintf(out.data(), out.size(), unit > 0 && size < 10 ? "%.1f %s" : "%.0f %s", size, kUnits[unit]);
    return out.data();
}

} // namespace guoi::window
