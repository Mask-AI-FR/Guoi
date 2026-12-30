#include "window/place_text.hpp"

#include <charconv>

namespace guoi::window {

namespace {

// Takes ":12" off the end. Nothing when there is no number there.
std::optional<int> take_number(std::string_view& words) {
    std::string_view rest = words;
    if (rest.ends_with(':')) rest.remove_suffix(1); // "main.go:12:" is cut from a longer message
    const std::size_t colon = rest.rfind(':');
    if (colon == std::string_view::npos || colon == 0 || colon + 1 == rest.size()) return std::nullopt;
    const std::string_view digits = rest.substr(colon + 1);
    int number = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
    if (error != std::errc{} || end != digits.data() + digits.size() || number < 1) return std::nullopt;
    words = rest.substr(0, colon);
    return number;
}

} // namespace

PlaceText parse_place(std::string_view words) {
    std::optional<int> last = take_number(words);
    if (!last) return {std::string(words), std::nullopt};
    const std::optional<int> before = take_number(words);
    const text::Position at{(before ? *before : *last) - 1, before ? *last - 1 : 0};
    return {std::string(words), text::Range{at, at}};
}

} // namespace guoi::window
