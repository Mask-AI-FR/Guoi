// "main.go:12:4": how compilers, and people in a terminal, name a place.
#pragma once

#include "text/text.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace guoi::window {

struct PlaceText {
    std::string path;
    std::optional<text::Range> at; // counts from 0, unlike the text
};
[[nodiscard]] PlaceText parse_place(std::string_view words);

} // namespace guoi::window
