// The text of a file as the editor shows it, for searching and replacing in
// files that are not open.
#pragma once

#include "text/encoding.hpp"

#include <cstdint>
#include <string>

namespace guoi::project {

// Bigger ones are data, not something a person wrote.
inline constexpr std::uintmax_t kLargestSearched = 10ull * 1024 * 1024;

struct Contents {
    enum class Kind { text, no_text, unreadable };
    Kind kind = Kind::unreadable;
    std::string text;      // valid UTF-8 with '\n' between the lines
    guoi::text::Format format; // what the file used, to write it back the same way
    std::string trouble;   // why it could not be read
};

[[nodiscard]] Contents contents_of(std::string bytes);
[[nodiscard]] Contents read_contents(const std::string& path);

} // namespace guoi::project
